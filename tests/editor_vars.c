#include "check.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <mathot/editor.h>
#include <stdio.h>

typedef struct {
  const void *lhs;
  const void *rhs;
  size_t len;
} ByteSpanPair;

typedef struct {
  const MtVarStore *snapshot;
  uint64_t expected_hash;
  uint64_t expected_changes;
} StoreExpect;

static bool bytes_equal(ByteSpanPair pair) {
  const unsigned char *a = (const unsigned char *)pair.lhs;
  const unsigned char *b = (const unsigned char *)pair.rhs;
  for (size_t i = 0U; i < pair.len; ++i) {
    if (a[i] != b[i])
      return false;
  }
  return true;
}

typedef struct {
  const char *lhs;
  const char *rhs;
  size_t max_len;
} StrSpanPair;

static bool cstr_eq(StrSpanPair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  for (size_t i = 0U; i < pair.max_len; ++i) {
    if (pair.lhs[i] != pair.rhs[i])
      return false;
    if (pair.lhs[i] == '\0')
      return true;
  }
  return false;
}

static void make_indexed_name(char *dst, size_t cap, const char *prefix,
                              size_t index) {
  size_t pos = 0U;
  while (prefix[pos] != '\0' && pos + 1U < cap) {
    dst[pos] = prefix[pos];
    ++pos;
  }
  char digits[24];
  size_t n = 0U;
  size_t v = index;
  do {
    digits[n++] = (char)('0' + (int)(v % 10U));
    v /= 10U;
  } while (v != 0U && n < sizeof(digits));
  while (n > 0U && pos + 1U < cap)
    dst[pos++] = digits[--n];
  dst[pos] = '\0';
}

static void assert_store_unchanged(const MtVarStore *store,
                                   StoreExpect expect) {
  CHECK(bytes_equal((ByteSpanPair){
      .lhs = store, .rhs = expect.snapshot, .len = sizeof(*store)}));
  CHECK(mt_var_store_hash(store) == expect.expected_hash);
  CHECK(store->change_counter == expect.expected_changes);
}

static MtVarValue make_string_or_die(const char *text) {
  MtVarValue val;
  CHECK(mt_var_value_string(text, &val) == MT_SUCCESS);
  return val;
}

static void test_empty_and_validation(void) {
  mt_var_store_init(nullptr);

  MtVarStore a;
  MtVarStore b;
  mt_var_store_init(&a);
  mt_var_store_init(&b);

  CHECK(a.count == 0U);
  CHECK(a.next_id == 1U);
  CHECK(a.change_counter == 0U);
  CHECK(mt_var_count_persistent(&a) == 0U);
  CHECK(mt_var_get(&a, 0U) == nullptr);
  CHECK(mt_var_get(&a, 1U) == nullptr);
  CHECK(mt_var_at(&a, 0U) == nullptr);
  CHECK(mt_var_find(&a, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U}, "score") ==
        nullptr);
  CHECK(mt_var_store_hash(&a) == mt_var_store_hash(&b));
  CHECK(mt_var_store_hash(nullptr) != mt_var_store_hash(&a));

  CHECK(mt_var_name_valid("a"));
  CHECK(mt_var_name_valid("_"));
  CHECK(mt_var_name_valid("player_score_01"));
  CHECK(!mt_var_name_valid(nullptr));
  CHECK(!mt_var_name_valid(""));
  CHECK(!mt_var_name_valid("1score"));
  CHECK(!mt_var_name_valid("bad name"));
  CHECK(!mt_var_name_valid("bad-name"));
  CHECK(!mt_var_name_valid("bad.name"));
  CHECK(!mt_var_name_valid("bad|name"));
  CHECK(!mt_var_name_valid("bad\nname"));
  CHECK(!mt_var_name_valid("puan_\xc3\xa7"));

  char max_name[MT_VAR_NAME_MAX + 2U];
  for (size_t i = 0U; i < MT_VAR_NAME_MAX - 1U; ++i)
    max_name[i] = 'a';
  max_name[MT_VAR_NAME_MAX - 1U] = '\0';
  CHECK(mt_var_name_valid(max_name));
  max_name[MT_VAR_NAME_MAX - 1U] = 'b';
  max_name[MT_VAR_NAME_MAX] = '\0';
  CHECK(!mt_var_name_valid(max_name));

  CHECK(mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U}));
  CHECK(mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U}));
  CHECK(mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_NODE, 1U}));
  CHECK(!mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 1U}));
  CHECK(!mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_SCENE, 42U}));
  CHECK(!mt_var_scope_key_valid((MtVarScopeKey){MT_VAR_SCOPE_NODE, 0U}));
  CHECK(!mt_var_scope_key_valid((MtVarScopeKey){(MtVarScope)99U, 0U}));

  MtVarValue sv = mt_var_value_int64(777);
  CHECK(mt_var_value_string(nullptr, &sv) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sv.type == MT_VAR_INT64 && sv.as_int64 == 777);
  CHECK(mt_var_value_string("ok", nullptr) == MT_ERROR_INVALID_ARGUMENT);

  char max_str[MT_VAR_STRING_MAX + 2U];
  for (size_t i = 0U; i < MT_VAR_STRING_MAX - 1U; ++i)
    max_str[i] = 'z';
  max_str[MT_VAR_STRING_MAX - 1U] = '\0';
  CHECK(mt_var_value_string(max_str, &sv) == MT_SUCCESS);
  CHECK(sv.type == MT_VAR_STRING);
  CHECK(cstr_eq((StrSpanPair){sv.as_string, max_str, MT_VAR_STRING_MAX}));

  const MtVarValue sv_snap = sv;
  max_str[MT_VAR_STRING_MAX - 1U] = 'x';
  max_str[MT_VAR_STRING_MAX] = '\0';
  CHECK(mt_var_value_string(max_str, &sv) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(
      (ByteSpanPair){.lhs = &sv, .rhs = &sv_snap, .len = sizeof(sv)}));

  const MtVarValue neg_zero = mt_var_value_float(-0.0f);
  const MtVarValue pos_zero = mt_var_value_float(0.0f);
  const MtVarValue nan_val = mt_var_value_float(NAN);
  const MtVarValue inf_val = mt_var_value_float(INFINITY);
  CHECK(mt_var_value_equal((MtVarValuePair){&neg_zero, &pos_zero}));
  CHECK(!mt_var_value_equal((MtVarValuePair){&nan_val, &nan_val}));
  CHECK(!mt_var_value_equal((MtVarValuePair){&inf_val, &inf_val}));
  CHECK(!mt_var_value_equal((MtVarValuePair){nullptr, &pos_zero}));
  CHECK(!mt_var_value_equal((MtVarValuePair){&pos_zero, nullptr}));
}

static void test_scopes_types_and_change_counter(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  const MtVarValue label_init = make_string_or_die("Level 1");
  const MtVarValue label_utf8 = make_string_or_die("B\xc3\xb6l\xc3\xbcm 2");
  const MtVarValue label_empty = make_string_or_die("");

  uint64_t id_proj = 0U;
  uint64_t id_scene = 0U;
  uint64_t id_n10 = 0U;
  uint64_t id_n20 = 0U;
  uint64_t id_flag = 0U;
  uint64_t id_title = 0U;

  const MtVarSpec s_proj = {.scope = MT_VAR_SCOPE_PROJECT,
                            .owner_node_id = 0U,
                            .name = "health",
                            .type = MT_VAR_INT64,
                            .initial_value = mt_var_value_int64(100),
                            .persistent = true};
  const MtVarSpec s_scene = {.scope = MT_VAR_SCOPE_SCENE,
                             .owner_node_id = 0U,
                             .name = "health",
                             .type = MT_VAR_FLOAT,
                             .initial_value = mt_var_value_float(-0.0f),
                             .persistent = false};
  const MtVarSpec s_n10 = {.scope = MT_VAR_SCOPE_NODE,
                           .owner_node_id = 10U,
                           .name = "health",
                           .type = MT_VAR_INT64,
                           .initial_value = mt_var_value_int64(INT64_MIN),
                           .persistent = false};
  const MtVarSpec s_n20 = {.scope = MT_VAR_SCOPE_NODE,
                           .owner_node_id = 20U,
                           .name = "health",
                           .type = MT_VAR_INT64,
                           .initial_value = mt_var_value_int64(INT64_MAX),
                           .persistent = true};
  const MtVarSpec s_flag = {.scope = MT_VAR_SCOPE_PROJECT,
                            .owner_node_id = 0U,
                            .name = "boss_defeated",
                            .type = MT_VAR_BOOL,
                            .initial_value = mt_var_value_bool(false),
                            .persistent = true};
  const MtVarSpec s_title = {.scope = MT_VAR_SCOPE_SCENE,
                             .owner_node_id = 0U,
                             .name = "banner",
                             .type = MT_VAR_STRING,
                             .initial_value = label_init,
                             .persistent = false};

  CHECK(mt_var_define(&store, &s_proj, &id_proj) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_scene, &id_scene) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_n10, &id_n10) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_n20, &id_n20) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_flag, &id_flag) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_title, &id_title) == MT_SUCCESS);

  CHECK(id_proj == 1U && id_scene == 2U && id_n10 == 3U && id_n20 == 4U &&
        id_flag == 5U && id_title == 6U);
  CHECK(store.count == 6U);
  CHECK(store.next_id == 7U);
  CHECK(store.change_counter == 0U);
  CHECK(mt_var_count_persistent(&store) == 3U);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U}) ==
        2U);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U}) ==
        2U);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 10U}) ==
        1U);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 20U}) ==
        1U);

  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U}, "health")
            ->id == id_proj);
  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U}, "health")
            ->id == id_scene);
  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 10U}, "health")
            ->id == id_n10);
  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 20U}, "health")
            ->id == id_n20);

  const uint64_t h_before_noop = mt_var_store_hash(&store);
  CHECK(mt_var_set(&store, id_scene, mt_var_value_float(0.0f)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_proj, mt_var_value_int64(100)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_flag, mt_var_value_bool(false)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_title, label_init) == MT_SUCCESS);
  CHECK(store.change_counter == 0U);
  CHECK(mt_var_store_hash(&store) == h_before_noop);

  CHECK(mt_var_set(&store, id_proj, mt_var_value_int64(85)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_scene, mt_var_value_float(12.5f)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_flag, mt_var_value_bool(true)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_title, label_utf8) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_title, label_empty) == MT_SUCCESS);
  CHECK(store.change_counter == 5U);
  CHECK(mt_var_get(&store, id_proj)->change_counter == 1U);
  CHECK(mt_var_get(&store, id_scene)->change_counter == 1U);
  CHECK(mt_var_get(&store, id_flag)->change_counter == 1U);
  CHECK(mt_var_get(&store, id_title)->change_counter == 2U);
  CHECK(mt_var_store_hash(&store) != h_before_noop);

  MtVarValue got;
  CHECK(mt_var_get_value(&store, id_proj, &got) == MT_SUCCESS);
  CHECK(got.type == MT_VAR_INT64 && got.as_int64 == 85);
  CHECK(mt_var_get_value(&store, id_title, &got) == MT_SUCCESS);
  CHECK(got.type == MT_VAR_STRING && got.as_string[0] == '\0');

  const uint64_t h_before_init = mt_var_store_hash(&store);
  CHECK(mt_var_set_initial(&store, id_proj, mt_var_value_int64(120)) ==
        MT_SUCCESS);
  CHECK(mt_var_get(&store, id_proj)->initial_value.as_int64 == 120);
  CHECK(mt_var_get(&store, id_proj)->current_value.as_int64 == 85);
  CHECK(store.change_counter == 5U);
  CHECK(mt_var_store_hash(&store) != h_before_init);

  const uint64_t h_before_pers = mt_var_store_hash(&store);
  CHECK(mt_var_set_persistent(&store, id_title, true) == MT_SUCCESS);
  CHECK(mt_var_count_persistent(&store) == 4U);
  CHECK(store.change_counter == 5U);
  CHECK(mt_var_store_hash(&store) != h_before_pers);
}

static void test_rename_preserves_id_and_bindings(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t bound_score_id = 0U;
  uint64_t node_score_id = 0U;
  const MtVarSpec proj_spec = {.scope = MT_VAR_SCOPE_PROJECT,
                               .owner_node_id = 0U,
                               .name = "score",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(0),
                               .persistent = true};
  const MtVarSpec node_spec = {.scope = MT_VAR_SCOPE_NODE,
                               .owner_node_id = 42U,
                               .name = "score",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(5),
                               .persistent = false};
  CHECK(mt_var_define(&store, &proj_spec, &bound_score_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &node_spec, &node_score_id) == MT_SUCCESS);
  CHECK(mt_var_set(&store, bound_score_id, mt_var_value_int64(150)) ==
        MT_SUCCESS);

  const uint64_t hash_before_rename = mt_var_store_hash(&store);
  CHECK(mt_var_rename(&store, bound_score_id, "player_points") == MT_SUCCESS);
  CHECK(mt_var_store_hash(&store) != hash_before_rename);
  CHECK(store.change_counter == 1U);

  const MtVarEntry *bound = mt_var_get(&store, bound_score_id);
  CHECK(bound != nullptr);
  CHECK(bound->id == bound_score_id);
  CHECK(cstr_eq((StrSpanPair){bound->name, "player_points", MT_VAR_NAME_MAX}));
  CHECK(bound->current_value.as_int64 == 150);
  CHECK(bound->change_counter == 1U);

  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U},
                    "score") == nullptr);
  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U},
                    "player_points") == bound);
  CHECK(mt_var_find(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 42U}, "score")
            ->id == node_score_id);

  /* Self-rename is a clean no-op. */
  const MtVarStore snap = store;
  const uint64_t h_same = mt_var_store_hash(&store);
  CHECK(mt_var_rename(&store, bound_score_id, "player_points") == MT_SUCCESS);
  assert_store_unchanged(&store, (StoreExpect){&snap, h_same, 1U});

  /* Writes through the stable ID continue working after rename. */
  CHECK(mt_var_set(&store, bound_score_id, mt_var_value_int64(250)) ==
        MT_SUCCESS);
  CHECK(mt_var_get(&store, bound_score_id)->current_value.as_int64 == 250);
  CHECK(mt_var_get(&store, bound_score_id)->change_counter == 2U);
  CHECK(store.change_counter == 2U);

  /* Re-defining the old name creates a distinct new ID. */
  uint64_t new_score_id = 0U;
  CHECK(mt_var_define(&store, &proj_spec, &new_score_id) == MT_SUCCESS);
  CHECK(new_score_id > node_score_id);
  CHECK(new_score_id != bound_score_id);
  CHECK(mt_var_get(&store, bound_score_id)->current_value.as_int64 == 250);
  CHECK(mt_var_get(&store, new_score_id)->current_value.as_int64 == 0);
}

static void test_persistent_capacity_and_monotonic_ids(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t ids[MT_VAR_STORE_MAX];
  char name[MT_VAR_NAME_MAX];
  for (size_t i = 0U; i < (size_t)MT_VAR_STORE_MAX; ++i) {
    const bool persist = i < 24U;
    make_indexed_name(name, sizeof(name), persist ? "persist_" : "temp_", i);
    MtVarSpec spec = {.scope = MT_VAR_SCOPE_PROJECT,
                      .owner_node_id = 0U,
                      .name = name,
                      .type = MT_VAR_INT64,
                      .initial_value = mt_var_value_int64((int64_t)i),
                      .persistent = persist};
    if ((i % 4U) == 1U) {
      spec.scope = MT_VAR_SCOPE_SCENE;
      spec.type = MT_VAR_BOOL;
      spec.initial_value = mt_var_value_bool((i & 1U) != 0U);
    } else if ((i % 4U) == 2U) {
      spec.scope = MT_VAR_SCOPE_NODE;
      spec.owner_node_id = 100U + (uint64_t)(i % 3U);
      spec.type = MT_VAR_FLOAT;
      spec.initial_value = mt_var_value_float((float)i * 0.25f);
    } else if ((i % 4U) == 3U) {
      spec.scope = MT_VAR_SCOPE_PROJECT;
      spec.type = MT_VAR_STRING;
      spec.initial_value = make_string_or_die(name);
    }
    CHECK(mt_var_define(&store, &spec, &ids[i]) == MT_SUCCESS);
    CHECK(ids[i] == (uint64_t)(i + 1U));
  }

  CHECK(store.count == (size_t)MT_VAR_STORE_MAX);
  CHECK(mt_var_count_persistent(&store) == 24U);

  const MtVarStore full_snap = store;
  const uint64_t full_hash = mt_var_store_hash(&store);
  uint64_t overflow_id = 0xDEADBEEFULL;
  const MtVarSpec extra = {.scope = MT_VAR_SCOPE_PROJECT,
                           .owner_node_id = 0U,
                           .name = "overflow_var",
                           .type = MT_VAR_INT64,
                           .initial_value = mt_var_value_int64(1),
                           .persistent = true};
  CHECK(mt_var_define(&store, &extra, &overflow_id) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(overflow_id == 0xDEADBEEFULL);
  assert_store_unchanged(&store, (StoreExpect){&full_snap, full_hash, 0U});

  /* Remove one entry and verify monotonic next_id never recycles removed ID. */
  const uint64_t removed_id = ids[10];
  CHECK(mt_var_remove(&store, removed_id) == MT_SUCCESS);
  CHECK(store.count == (size_t)MT_VAR_STORE_MAX - 1U);
  CHECK(mt_var_get(&store, removed_id) == nullptr);

  uint64_t new_id = 0U;
  CHECK(mt_var_define(&store, &extra, &new_id) == MT_SUCCESS);
  CHECK(new_id == (uint64_t)MT_VAR_STORE_MAX + 1U);
  CHECK(new_id != removed_id);
  CHECK(store.count == (size_t)MT_VAR_STORE_MAX);

  /* Remove all variables for node 100 and check remaining nodes survive. */
  const size_t n100_before =
      mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 100U});
  const size_t n101_before =
      mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 101U});
  CHECK(n100_before > 0U && n101_before > 0U);
  size_t removed_count = 0U;
  CHECK(mt_var_remove_node(&store, 100U, &removed_count) == MT_SUCCESS);
  CHECK(removed_count == n100_before);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 100U}) ==
        0U);
  CHECK(mt_var_count_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 101U}) ==
        n101_before);
}

static void test_reset_scope_and_reset_one(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t p_keep = 0U;
  uint64_t p_temp = 0U;
  uint64_t sc_keep = 0U;
  uint64_t sc_temp = 0U;
  uint64_t n1_keep = 0U;
  uint64_t n1_temp = 0U;
  uint64_t n2_temp = 0U;

  const MtVarSpec specs[7] = {{.scope = MT_VAR_SCOPE_PROJECT,
                               .owner_node_id = 0U,
                               .name = "p_keep",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(1),
                               .persistent = true},
                              {.scope = MT_VAR_SCOPE_PROJECT,
                               .owner_node_id = 0U,
                               .name = "p_temp",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(2),
                               .persistent = false},
                              {.scope = MT_VAR_SCOPE_SCENE,
                               .owner_node_id = 0U,
                               .name = "sc_keep",
                               .type = MT_VAR_FLOAT,
                               .initial_value = mt_var_value_float(3.0f),
                               .persistent = true},
                              {.scope = MT_VAR_SCOPE_SCENE,
                               .owner_node_id = 0U,
                               .name = "sc_temp",
                               .type = MT_VAR_BOOL,
                               .initial_value = mt_var_value_bool(false),
                               .persistent = false},
                              {.scope = MT_VAR_SCOPE_NODE,
                               .owner_node_id = 1U,
                               .name = "n1_keep",
                               .type = MT_VAR_STRING,
                               .initial_value = make_string_or_die("idle"),
                               .persistent = true},
                              {.scope = MT_VAR_SCOPE_NODE,
                               .owner_node_id = 1U,
                               .name = "n1_temp",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(10),
                               .persistent = false},
                              {.scope = MT_VAR_SCOPE_NODE,
                               .owner_node_id = 2U,
                               .name = "n2_temp",
                               .type = MT_VAR_INT64,
                               .initial_value = mt_var_value_int64(20),
                               .persistent = false}};
  uint64_t *id_ptrs[7] = {&p_keep,  &p_temp,  &sc_keep, &sc_temp,
                          &n1_keep, &n1_temp, &n2_temp};
  for (size_t i = 0U; i < 7U; ++i)
    CHECK(mt_var_define(&store, &specs[i], id_ptrs[i]) == MT_SUCCESS);

  CHECK(mt_var_set(&store, p_keep, mt_var_value_int64(11)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, p_temp, mt_var_value_int64(22)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, sc_keep, mt_var_value_float(33.5f)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, sc_temp, mt_var_value_bool(true)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, n1_keep, make_string_or_die("run")) == MT_SUCCESS);
  CHECK(mt_var_set(&store, n1_temp, mt_var_value_int64(110)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, n2_temp, mt_var_value_int64(220)) == MT_SUCCESS);
  CHECK(store.change_counter == 7U);

  /* Reset non-persistent SCENE vars only. */
  size_t changed = 99U;
  CHECK(mt_var_reset_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U},
                           MT_VAR_RESET_NON_PERSISTENT,
                           &changed) == MT_SUCCESS);
  CHECK(changed == 1U);
  CHECK(store.change_counter == 8U);
  CHECK(mt_var_get(&store, sc_temp)->current_value.as_bool == false);
  CHECK(mt_var_get(&store, sc_temp)->change_counter == 2U);
  CHECK(mt_var_get(&store, sc_keep)->current_value.as_float == 33.5f);
  CHECK(mt_var_get(&store, p_temp)->current_value.as_int64 == 22);

  /* Repeating the same reset does nothing and leaves hash untouched. */
  const MtVarStore snap = store;
  const uint64_t hash_after_sc = mt_var_store_hash(&store);
  CHECK(mt_var_reset_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U},
                           MT_VAR_RESET_NON_PERSISTENT,
                           &changed) == MT_SUCCESS);
  CHECK(changed == 0U);
  assert_store_unchanged(&store, (StoreExpect){&snap, hash_after_sc, 8U});

  /* Reset ALL SCENE vars now resets persistent sc_keep too. */
  CHECK(mt_var_reset_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_SCENE, 0U},
                           MT_VAR_RESET_ALL, &changed) == MT_SUCCESS);
  CHECK(changed == 1U);
  CHECK(store.change_counter == 9U);
  CHECK(mt_var_get(&store, sc_keep)->current_value.as_float == 3.0f);

  /* Reset NODE(1) ALL does not touch NODE(2) or PROJECT. */
  CHECK(mt_var_reset_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_NODE, 1U},
                           MT_VAR_RESET_ALL, &changed) == MT_SUCCESS);
  CHECK(changed == 2U);
  CHECK(store.change_counter == 11U);
  CHECK(cstr_eq(
      (StrSpanPair){mt_var_get(&store, n1_keep)->current_value.as_string,
                    "idle", MT_VAR_STRING_MAX}));
  CHECK(mt_var_get(&store, n1_temp)->current_value.as_int64 == 10);
  CHECK(mt_var_get(&store, n2_temp)->current_value.as_int64 == 220);

  /* Single-variable reset increments change_counter only when value differs. */
  bool one_changed = false;
  CHECK(mt_var_reset_one(&store, p_keep, &one_changed) == MT_SUCCESS);
  CHECK(one_changed);
  CHECK(mt_var_get(&store, p_keep)->current_value.as_int64 == 1);
  CHECK(store.change_counter == 12U);

  CHECK(mt_var_reset_one(&store, p_keep, &one_changed) == MT_SUCCESS);
  CHECK(!one_changed);
  CHECK(store.change_counter == 12U);
}

static void test_atomic_error_invariance(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t id_bool = 0U;
  uint64_t id_i64 = 0U;
  uint64_t id_f32 = 0U;
  uint64_t id_str = 0U;
  uint64_t id_node = 0U;

  const MtVarSpec s_b = {.scope = MT_VAR_SCOPE_PROJECT,
                         .owner_node_id = 0U,
                         .name = "flag",
                         .type = MT_VAR_BOOL,
                         .initial_value = mt_var_value_bool(true),
                         .persistent = true};
  const MtVarSpec s_i = {.scope = MT_VAR_SCOPE_PROJECT,
                         .owner_node_id = 0U,
                         .name = "coins",
                         .type = MT_VAR_INT64,
                         .initial_value = mt_var_value_int64(7),
                         .persistent = true};
  const MtVarSpec s_f = {.scope = MT_VAR_SCOPE_SCENE,
                         .owner_node_id = 0U,
                         .name = "speed",
                         .type = MT_VAR_FLOAT,
                         .initial_value = mt_var_value_float(4.5f),
                         .persistent = false};
  const MtVarSpec s_s = {.scope = MT_VAR_SCOPE_SCENE,
                         .owner_node_id = 0U,
                         .name = "label",
                         .type = MT_VAR_STRING,
                         .initial_value = make_string_or_die("ready"),
                         .persistent = false};
  const MtVarSpec s_n = {.scope = MT_VAR_SCOPE_NODE,
                         .owner_node_id = 77U,
                         .name = "hp",
                         .type = MT_VAR_INT64,
                         .initial_value = mt_var_value_int64(50),
                         .persistent = false};

  CHECK(mt_var_define(&store, &s_b, &id_bool) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_i, &id_i64) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_f, &id_f32) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_s, &id_str) == MT_SUCCESS);
  CHECK(mt_var_define(&store, &s_n, &id_node) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_i64, mt_var_value_int64(19)) == MT_SUCCESS);

  const MtVarStore snap = store;
  const StoreExpect expect = {.snapshot = &snap,
                              .expected_hash = mt_var_store_hash(&store),
                              .expected_changes = store.change_counter};

  /* Type mismatches on define, set, and set_initial. */
  const MtVarValue vals[4] = {mt_var_value_bool(false), mt_var_value_int64(3),
                              mt_var_value_float(1.5f),
                              make_string_or_die("x")};
  const uint64_t ids[4] = {id_bool, id_i64, id_f32, id_str};
  for (size_t i = 0U; i < 4U; ++i) {
    for (size_t j = 0U; j < 4U; ++j) {
      if (i == j)
        continue;
      CHECK(mt_var_set(&store, ids[i], vals[j]) == MT_ERROR_INVALID_ARGUMENT);
      assert_store_unchanged(&store, expect);
      CHECK(mt_var_set_initial(&store, ids[i], vals[j]) ==
            MT_ERROR_INVALID_ARGUMENT);
      assert_store_unchanged(&store, expect);
    }
  }

  MtVarSpec bad_spec = s_i;
  bad_spec.name = "type_mismatch";
  bad_spec.initial_value = mt_var_value_float(1.0f);
  CHECK(mt_var_define(&store, &bad_spec, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);

  bad_spec = s_i;
  bad_spec.name = "bad_type_enum";
  bad_spec.type = (MtVarType)99U;
  bad_spec.initial_value.type = (MtVarType)99U;
  CHECK(mt_var_define(&store, &bad_spec, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);

  /* NaN, +Inf, -Inf, -NaN on define, set, and set_initial. */
  const float bad_floats[4] = {NAN, -NAN, INFINITY, -INFINITY};
  for (size_t i = 0U; i < 4U; ++i) {
    const MtVarValue fv = mt_var_value_float(bad_floats[i]);
    bad_spec = s_f;
    bad_spec.name = "bad_float";
    bad_spec.initial_value = fv;
    CHECK(mt_var_define(&store, &bad_spec, nullptr) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_set(&store, id_f32, fv) == MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_set_initial(&store, id_f32, fv) == MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
  }

  /* Unterminated raw string buffer rejected atomically. */
  MtVarValue unterminated = make_string_or_die("x");
  for (size_t i = 0U; i < (size_t)MT_VAR_STRING_MAX; ++i)
    unterminated.as_string[i] = 'A';
  bad_spec = s_s;
  bad_spec.name = "bad_str";
  bad_spec.initial_value = unterminated;
  CHECK(mt_var_define(&store, &bad_spec, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_set(&store, id_str, unterminated) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_set_initial(&store, id_str, unterminated) ==
        MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);

  /* Invalid and duplicate names on define and rename. */
  const char *const bad_names[6] = {nullptr,     "",    "0bad",
                                    "has space", "a|b", "a.b"};
  for (size_t i = 0U; i < 6U; ++i) {
    bad_spec = s_i;
    bad_spec.name = bad_names[i];
    CHECK(mt_var_define(&store, &bad_spec, nullptr) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_rename(&store, id_i64, bad_names[i]) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
  }

  CHECK(mt_var_define(&store, &s_i, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_define(&store, &s_s, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_define(&store, &s_n, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_rename(&store, id_i64, "flag") == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);

  /* Scope / owner mismatches on define, reset_scope, and remove_node. */
  const MtVarScopeKey bad_scopes[4] = {{MT_VAR_SCOPE_PROJECT, 1U},
                                       {MT_VAR_SCOPE_SCENE, 2U},
                                       {MT_VAR_SCOPE_NODE, 0U},
                                       {(MtVarScope)77U, 0U}};
  size_t sentinel_count = 1234U;
  for (size_t i = 0U; i < 4U; ++i) {
    bad_spec = s_i;
    bad_spec.name = "bad_scope_var";
    bad_spec.scope = bad_scopes[i].scope;
    bad_spec.owner_node_id = bad_scopes[i].owner_node_id;
    CHECK(mt_var_define(&store, &bad_spec, nullptr) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_reset_scope(&store, bad_scopes[i], MT_VAR_RESET_ALL,
                             &sentinel_count) == MT_ERROR_INVALID_ARGUMENT);
    CHECK(sentinel_count == 1234U);
    assert_store_unchanged(&store, expect);
  }
  CHECK(mt_var_reset_scope(&store, (MtVarScopeKey){MT_VAR_SCOPE_PROJECT, 0U},
                           (MtVarResetMode)55U,
                           &sentinel_count) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel_count == 1234U);
  assert_store_unchanged(&store, expect);
  CHECK(mt_var_remove_node(&store, 0U, &sentinel_count) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel_count == 1234U);
  assert_store_unchanged(&store, expect);

  /* Missing IDs leave store and output sentinels untouched. */
  const uint64_t missing_ids[2] = {0U, 99999U};
  MtVarValue sentinel_val = mt_var_value_int64(-555);
  bool sentinel_changed = true;
  for (size_t i = 0U; i < 2U; ++i) {
    const uint64_t mid = missing_ids[i];
    CHECK(mt_var_set(&store, mid, mt_var_value_int64(1)) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_set_initial(&store, mid, mt_var_value_int64(1)) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_set_persistent(&store, mid, false) ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_rename(&store, mid, "valid_name") ==
          MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_remove(&store, mid) == MT_ERROR_INVALID_ARGUMENT);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_reset_one(&store, mid, &sentinel_changed) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(sentinel_changed == true);
    assert_store_unchanged(&store, expect);
    CHECK(mt_var_get_value(&store, mid, &sentinel_val) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(sentinel_val.type == MT_VAR_INT64 && sentinel_val.as_int64 == -555);
    assert_store_unchanged(&store, expect);
  }

  /* Null store / null spec / uninitialized store / ID overflow / corrupt count.
   */
  CHECK(mt_var_define(nullptr, &s_i, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_define(&store, nullptr, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);

  MtVarStore uninit = {0};
  const MtVarStore uninit_snap = uninit;
  const uint64_t uninit_hash = mt_var_store_hash(&uninit);
  CHECK(mt_var_define(&uninit, &s_i, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&uninit, (StoreExpect){&uninit_snap, uninit_hash, 0U});

  MtVarStore max_id_store;
  mt_var_store_init(&max_id_store);
  max_id_store.next_id = UINT64_MAX;
  const MtVarStore max_id_snap = max_id_store;
  const uint64_t max_id_hash = mt_var_store_hash(&max_id_store);
  CHECK(mt_var_define(&max_id_store, &s_i, nullptr) == MT_ERROR_OUT_OF_MEMORY);
  assert_store_unchanged(&max_id_store,
                         (StoreExpect){&max_id_snap, max_id_hash, 0U});

  MtVarStore corrupt;
  mt_var_store_init(&corrupt);
  corrupt.count = (size_t)MT_VAR_STORE_MAX + 5U;
  CHECK(mt_var_define(&corrupt, &s_i, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_get(&corrupt, 1U) == nullptr);
  CHECK(mt_var_at(&corrupt, 0U) == nullptr);
  CHECK(mt_var_count_persistent(&corrupt) == 0U);
  CHECK(mt_var_store_hash(&corrupt) != mt_var_store_hash(nullptr));
}

static void test_deterministic_fnv_digest(void) {
  MtVarStore s1;
  MtVarStore s2;
  mt_var_store_init(&s1);
  mt_var_store_init(&s2);

  const MtVarSpec a = {.scope = MT_VAR_SCOPE_PROJECT,
                       .owner_node_id = 0U,
                       .name = "score",
                       .type = MT_VAR_INT64,
                       .initial_value = mt_var_value_int64(0),
                       .persistent = true};
  const MtVarSpec b = {.scope = MT_VAR_SCOPE_NODE,
                       .owner_node_id = 5U,
                       .name = "speed",
                       .type = MT_VAR_FLOAT,
                       .initial_value = mt_var_value_float(2.25f),
                       .persistent = false};
  uint64_t a1 = 0U;
  uint64_t a2 = 0U;
  uint64_t b1 = 0U;
  uint64_t b2 = 0U;

  CHECK(mt_var_define(&s1, &a, &a1) == MT_SUCCESS);
  CHECK(mt_var_define(&s2, &a, &a2) == MT_SUCCESS);
  CHECK(mt_var_define(&s1, &b, &b1) == MT_SUCCESS);
  CHECK(mt_var_define(&s2, &b, &b2) == MT_SUCCESS);
  CHECK(mt_var_store_hash(&s1) == mt_var_store_hash(&s2));

  CHECK(mt_var_rename(&s1, a1, "total_points") == MT_SUCCESS);
  CHECK(mt_var_store_hash(&s1) != mt_var_store_hash(&s2));
  CHECK(mt_var_rename(&s2, a2, "total_points") == MT_SUCCESS);
  CHECK(mt_var_store_hash(&s1) == mt_var_store_hash(&s2));

  CHECK(mt_var_set(&s1, a1, mt_var_value_int64(99)) == MT_SUCCESS);
  CHECK(mt_var_set(&s1, b1, mt_var_value_float(FLT_MAX)) == MT_SUCCESS);
  CHECK(mt_var_set(&s2, a2, mt_var_value_int64(99)) == MT_SUCCESS);
  CHECK(mt_var_set(&s2, b2, mt_var_value_float(FLT_MAX)) == MT_SUCCESS);
  CHECK(mt_var_store_hash(&s1) == mt_var_store_hash(&s2));
}

static size_t cstr_len(const char *s) {
  size_t n = 0U;
  while (s && s[n] != '\0')
    ++n;
  return n;
}

static void test_persistent_snapshot_codec_and_roundtrip(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  /* Define 20 persistent vars (all 4 types, all 3 scopes) + 8 non-persistent.
   */
  uint64_t pids[20];
  uint64_t npids[8];
  char name[MT_VAR_NAME_MAX];

  char max_str[MT_VAR_STRING_MAX];
  for (size_t i = 0U; i < (size_t)MT_VAR_STRING_MAX - 1U; ++i)
    max_str[i] = (char)('a' + (int)(i % 26U));
  max_str[MT_VAR_STRING_MAX - 1U] = '\0';

  for (size_t i = 0U; i < 20U; ++i) {
    make_indexed_name(name, sizeof(name), "pvar_", i);
    MtVarSpec spec = {.name = name, .persistent = true};
    if ((i % 3U) == 0U) {
      spec.scope = MT_VAR_SCOPE_PROJECT;
      spec.owner_node_id = 0U;
    } else if ((i % 3U) == 1U) {
      spec.scope = MT_VAR_SCOPE_SCENE;
      spec.owner_node_id = 0U;
    } else {
      spec.scope = MT_VAR_SCOPE_NODE;
      spec.owner_node_id = 10U + (uint64_t)i;
    }
    if ((i % 4U) == 0U) {
      spec.type = MT_VAR_BOOL;
      spec.initial_value = mt_var_value_bool(false);
    } else if ((i % 4U) == 1U) {
      spec.type = MT_VAR_INT64;
      spec.initial_value = mt_var_value_int64((int64_t)i);
    } else if ((i % 4U) == 2U) {
      spec.type = MT_VAR_FLOAT;
      spec.initial_value = mt_var_value_float(-0.0f);
    } else {
      spec.type = MT_VAR_STRING;
      spec.initial_value = make_string_or_die("init");
    }
    CHECK(mt_var_define(&store, &spec, &pids[i]) == MT_SUCCESS);
  }

  for (size_t i = 0U; i < 8U; ++i) {
    make_indexed_name(name, sizeof(name), "temp_", i);
    MtVarSpec spec = {.name = name, .persistent = false};
    if ((i % 3U) == 0U) {
      spec.scope = MT_VAR_SCOPE_PROJECT;
      spec.owner_node_id = 0U;
    } else if ((i % 3U) == 1U) {
      spec.scope = MT_VAR_SCOPE_SCENE;
      spec.owner_node_id = 0U;
    } else {
      spec.scope = MT_VAR_SCOPE_NODE;
      spec.owner_node_id = 500U + (uint64_t)i;
    }
    if ((i % 4U) == 0U) {
      spec.type = MT_VAR_BOOL;
      spec.initial_value = mt_var_value_bool(false);
    } else if ((i % 4U) == 1U) {
      spec.type = MT_VAR_INT64;
      spec.initial_value = mt_var_value_int64(77);
    } else if ((i % 4U) == 2U) {
      spec.type = MT_VAR_FLOAT;
      spec.initial_value = mt_var_value_float(1.25f);
    } else {
      spec.type = MT_VAR_STRING;
      spec.initial_value = make_string_or_die("clean");
    }
    CHECK(mt_var_define(&store, &spec, &npids[i]) == MT_SUCCESS);
  }

  /* Mutate all 20 persistent vars across edge values and all 8 non-persistent.
   */
  const char *const kStrVals[5] = {"", "B\xc3\xb6l\xc3\xbcm 2",
                                   "pipe|eq=nl\nret\r", "plain text", max_str};
  const float kFloatVals[5] = {0.0f, -0.0f, 3.1415925f, FLT_MIN, -FLT_MAX};
  const int64_t kIntVals[5] = {INT64_MIN, -42, 0, 1337, INT64_MAX};
  for (size_t i = 0U; i < 20U; ++i) {
    const size_t k = i / 4U;
    if ((i % 4U) == 0U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_bool((k & 1U) == 0U)) ==
            MT_SUCCESS);
    else if ((i % 4U) == 1U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_int64(kIntVals[k])) ==
            MT_SUCCESS);
    else if ((i % 4U) == 2U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_float(kFloatVals[k])) ==
            MT_SUCCESS);
    else
      CHECK(mt_var_set(&store, pids[i], make_string_or_die(kStrVals[k])) ==
            MT_SUCCESS);
  }
  for (size_t i = 0U; i < 8U; ++i) {
    if ((i % 4U) == 0U)
      CHECK(mt_var_set(&store, npids[i], mt_var_value_bool(true)) ==
            MT_SUCCESS);
    else if ((i % 4U) == 1U)
      CHECK(mt_var_set(&store, npids[i], mt_var_value_int64(-999)) ==
            MT_SUCCESS);
    else if ((i % 4U) == 2U)
      CHECK(mt_var_set(&store, npids[i], mt_var_value_float(99.5f)) ==
            MT_SUCCESS);
    else
      CHECK(mt_var_set(&store, npids[i], make_string_or_die("dirty")) ==
            MT_SUCCESS);
  }

  /* Capture snapshot: exactly 20 persistent vars, 0 non-persistent. */
  MtVarPersistSnapshot snap;
  mt_var_persist_init(&snap);
  CHECK(mt_var_persist_capture(&store, &snap) == MT_SUCCESS);
  CHECK(snap.count == 20U);
  const uint64_t expected_phash = mt_var_persist_hash(&snap);
  CHECK(expected_phash == mt_var_store_persistent_hash(&store));

  /* Serialize & parse checksummed text snapshot. */
  static char text_buf[32768];
  size_t text_len = 0U;
  CHECK(mt_var_persist_format_text(&snap, text_buf, sizeof(text_buf),
                                   &text_len) == MT_SUCCESS);
  CHECK(text_len > 0U && text_len < sizeof(text_buf));

  MtVarPersistSnapshot parsed;
  mt_var_persist_init(&parsed);
  MtVarPersistStatus st = MT_VAR_PERSIST_ERR_SYNTAX;
  CHECK(mt_var_persist_parse_text(text_buf, text_len, &parsed, &st) ==
        MT_SUCCESS);
  CHECK(st == MT_VAR_PERSIST_OK);
  CHECK(parsed.count == 20U);
  CHECK(mt_var_persist_hash(&parsed) == expected_phash);

  /* Rename 4 persistent variables, overwrite every var with bogus values, then
   * restore: persistent vars recover by stable ID, non-persistent reset. */
  CHECK(mt_var_rename(&store, pids[0], "renamed_bool") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, pids[1], "renamed_int") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, pids[2], "renamed_float") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, pids[3], "renamed_str") == MT_SUCCESS);
  for (size_t i = 0U; i < 20U; ++i) {
    if ((i % 4U) == 0U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_bool(false)) ==
            MT_SUCCESS);
    else if ((i % 4U) == 1U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_int64(12345)) ==
            MT_SUCCESS);
    else if ((i % 4U) == 2U)
      CHECK(mt_var_set(&store, pids[i], mt_var_value_float(7.75f)) ==
            MT_SUCCESS);
    else
      CHECK(mt_var_set(&store, pids[i], make_string_or_die("wrong")) ==
            MT_SUCCESS);
  }
  CHECK(mt_var_persist_apply(&store, &parsed, &st) == MT_SUCCESS);
  CHECK(st == MT_VAR_PERSIST_OK);
  CHECK(mt_var_store_persistent_hash(&store) == expected_phash);

  for (size_t i = 0U; i < 20U; ++i) {
    const size_t k = i / 4U;
    const MtVarEntry *e = mt_var_get(&store, pids[i]);
    CHECK(e != nullptr);
    if ((i % 4U) == 0U)
      CHECK(e->current_value.as_bool == ((k & 1U) == 0U));
    else if ((i % 4U) == 1U)
      CHECK(e->current_value.as_int64 == kIntVals[k]);
    else if ((i % 4U) == 2U)
      CHECK(e->current_value.as_float ==
            (kFloatVals[k] == 0.0f ? 0.0f : kFloatVals[k]));
    else
      CHECK(cstr_eq((StrSpanPair){e->current_value.as_string, kStrVals[k],
                                  MT_VAR_STRING_MAX}));
  }
  for (size_t i = 0U; i < 8U; ++i) {
    const MtVarEntry *e = mt_var_get(&store, npids[i]);
    CHECK(e != nullptr);
    CHECK(mt_var_value_equal(
        (MtVarValuePair){.lhs = &e->current_value, .rhs = &e->initial_value}));
  }

  /* mt_var_reset_all across all scopes. */
  CHECK(mt_var_set(&store, npids[0], mt_var_value_bool(true)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, npids[1], mt_var_value_int64(999)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, npids[2], mt_var_value_float(4.5f)) == MT_SUCCESS);
  size_t reset_n = 0U;
  CHECK(mt_var_reset_all(&store, MT_VAR_RESET_NON_PERSISTENT, &reset_n) ==
        MT_SUCCESS);
  CHECK(reset_n == 3U);
  CHECK(mt_var_store_persistent_hash(&store) == expected_phash);

  /* Scene .vars definition codec roundtrip preserving ID gap and next_id. */
  CHECK(mt_var_remove(&store, npids[7]) == MT_SUCCESS);
  size_t defs_len = 0U;
  CHECK(mt_var_store_format_text(&store, text_buf, sizeof(text_buf),
                                 &defs_len) == MT_SUCCESS);
  MtVarStore reloaded;
  mt_var_store_init(&reloaded);
  CHECK(mt_var_store_parse_text(text_buf, defs_len, &reloaded, &st) ==
        MT_SUCCESS);
  CHECK(st == MT_VAR_PERSIST_OK);
  CHECK(reloaded.count == store.count && reloaded.next_id == store.next_id);
  CHECK(mt_var_get(&reloaded, pids[3]) != nullptr);
  CHECK(cstr_eq((StrSpanPair){mt_var_get(&reloaded, pids[3])->name,
                              "renamed_str", MT_VAR_NAME_MAX}));
  CHECK(mt_var_persist_apply(&reloaded, &parsed, &st) == MT_SUCCESS);
  CHECK(mt_var_store_persistent_hash(&reloaded) == expected_phash);

  /* Full 64-variable persistent capacity roundtrip (all 4 types). */
  MtVarStore full;
  mt_var_store_init(&full);
  for (size_t i = 0U; i < (size_t)MT_VAR_STORE_MAX; ++i) {
    make_indexed_name(name, sizeof(name), "full_", i);
    MtVarSpec sp = {.scope = MT_VAR_SCOPE_PROJECT,
                    .owner_node_id = 0U,
                    .name = name,
                    .persistent = true};
    if ((i % 4U) == 0U) {
      sp.type = MT_VAR_BOOL;
      sp.initial_value = mt_var_value_bool((i & 4U) != 0U);
    } else if ((i % 4U) == 1U) {
      sp.type = MT_VAR_INT64;
      sp.initial_value = mt_var_value_int64((int64_t)(i * 100U));
    } else if ((i % 4U) == 2U) {
      sp.type = MT_VAR_FLOAT;
      sp.initial_value = mt_var_value_float((float)i * 0.5f);
    } else {
      sp.type = MT_VAR_STRING;
      sp.initial_value = make_string_or_die(name);
    }
    uint64_t fid = 0U;
    CHECK(mt_var_define(&full, &sp, &fid) == MT_SUCCESS);
    if ((i % 4U) == 1U)
      CHECK(mt_var_set(&full, fid, mt_var_value_int64((int64_t)i + 5000)) ==
            MT_SUCCESS);
  }
  MtVarPersistSnapshot full_snap;
  mt_var_persist_init(&full_snap);
  CHECK(mt_var_persist_capture(&full, &full_snap) == MT_SUCCESS);
  CHECK(full_snap.count == (size_t)MT_VAR_STORE_MAX);
  CHECK(mt_var_persist_format_text(&full_snap, text_buf, sizeof(text_buf),
                                   &text_len) == MT_SUCCESS);
  MtVarPersistSnapshot full_re;
  mt_var_persist_init(&full_re);
  CHECK(mt_var_persist_parse_text(text_buf, text_len, &full_re, &st) ==
        MT_SUCCESS);
  CHECK(full_re.count == (size_t)MT_VAR_STORE_MAX);
  CHECK(mt_var_persist_hash(&full_re) == mt_var_persist_hash(&full_snap));
}

static void test_persistent_negative_and_atomic_rollback(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t id_i = 0U;
  uint64_t id_f = 0U;
  uint64_t id_n = 0U;
  uint64_t id_np = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .name = "gold",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(10),
                                   .persistent = true},
                      &id_i) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .name = "ratio",
                                   .type = MT_VAR_FLOAT,
                                   .initial_value = mt_var_value_float(1.5f),
                                   .persistent = true},
                      &id_f) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                   .owner_node_id = 42U,
                                   .name = "hp",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(100),
                                   .persistent = true},
                      &id_n) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .name = "ephemeral",
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(0),
                                   .persistent = false},
                      &id_np) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_i, mt_var_value_int64(55)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, id_np, mt_var_value_int64(88)) == MT_SUCCESS);

  MtVarPersistSnapshot good;
  mt_var_persist_init(&good);
  CHECK(mt_var_persist_capture(&store, &good) == MT_SUCCESS);

  const MtVarStore snap = store;
  const StoreExpect expect = {.snapshot = &snap,
                              .expected_hash = mt_var_store_hash(&store),
                              .expected_changes = store.change_counter};
  MtVarPersistStatus st = MT_VAR_PERSIST_OK;

  /* 1. Missing ID after valid record -> zero mutation. */
  MtVarPersistSnapshot bad = good;
  bad.items[0].value = mt_var_value_int64(999);
  bad.items[bad.count] = bad.items[0];
  bad.items[bad.count].id = 9999U;
  bad.count++;
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_MISSING_ID);
  assert_store_unchanged(&store, expect);

  /* 2. Type mismatch -> zero mutation. */
  bad = good;
  bad.items[0].value = mt_var_value_int64(777);
  bad.items[1].type = MT_VAR_INT64;
  bad.items[1].value = mt_var_value_int64(3);
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_TYPE_MISMATCH);
  assert_store_unchanged(&store, expect);

  /* 3. Scope / owner_node_id mismatch -> zero mutation. */
  bad = good;
  bad.items[2].owner_node_id = 43U;
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_SCOPE_MISMATCH);
  assert_store_unchanged(&store, expect);

  /* 4. Targeting non-persistent variable -> zero mutation. */
  bad = good;
  bad.items[bad.count] = (MtVarPersistRecord){.id = id_np,
                                              .owner_node_id = 0U,
                                              .scope = MT_VAR_SCOPE_SCENE,
                                              .type = MT_VAR_INT64,
                                              .name = "ephemeral",
                                              .value = mt_var_value_int64(12)};
  bad.count++;
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_NOT_PERSISTENT);
  assert_store_unchanged(&store, expect);

  /* 5. Duplicate ID in snapshot -> zero mutation. */
  bad = good;
  bad.items[bad.count++] = good.items[0];
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_DUPLICATE_ID);
  assert_store_unchanged(&store, expect);

  /* 6. Capacity overflow in snapshot -> zero mutation. */
  bad = good;
  bad.count = (size_t)MT_VAR_PERSIST_MAX + 1U;
  CHECK(mt_var_persist_apply(&store, &bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_CAPACITY);
  assert_store_unchanged(&store, expect);

  /* 7. Corrupt / truncated / bad-version / NUL / NaN / bad-hex text rejected
   *    without mutating output snapshot or store. */
  static char valid_text[4096];
  size_t valid_len = 0U;
  CHECK(mt_var_persist_format_text(&good, valid_text, sizeof(valid_text),
                                   &valid_len) == MT_SUCCESS);

  MtVarPersistSnapshot keep = good;
  const uint64_t keep_hash = mt_var_persist_hash(&keep);

  /* Corrupt checksum */
  valid_text[30] = valid_text[30] == 'a' ? 'b' : 'a';
  CHECK(mt_var_persist_parse_text(valid_text, valid_len, &keep, &st) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_VAR_PERSIST_ERR_CHECKSUM);
  CHECK(mt_var_persist_hash(&keep) == keep_hash);

  /* Truncated text */
  CHECK(mt_var_persist_format_text(&good, valid_text, sizeof(valid_text),
                                   &valid_len) == MT_SUCCESS);
  CHECK(mt_var_persist_parse_text(valid_text, valid_len - 5U, &keep, &st) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_persist_hash(&keep) == keep_hash);

  /* Embedded NUL */
  static const char kNulText[] =
      "mathot-vars-save-v1\nchecksum=0000000000000000\ncount=0\0\n";
  CHECK(mt_var_persist_parse_text(kNulText, sizeof(kNulText) - 1U, &keep,
                                  &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_persist_hash(&keep) == keep_hash);

  /* Unsupported version & leading zero */
  static const char kV2[] =
      "mathot-vars-save-v2\nchecksum=0000000000000000\ncount=0\n";
  CHECK(mt_var_persist_parse_text(kV2, cstr_len(kV2), &keep, &st) ==
        MT_ERROR_UNSUPPORTED);
  CHECK(st == MT_VAR_PERSIST_ERR_VERSION);

  static const char kV01[] =
      "mathot-vars-save-v01\nchecksum=0000000000000000\ncount=0\n";
  CHECK(mt_var_persist_parse_text(kV01, cstr_len(kV01), &keep, &st) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Record parse negatives: NaN float hex, Inf float hex, odd/NUL string hex */
  MtVarPersistRecord rec_keep = good.items[0];
  static const char *const kBadRecs[] = {
      "1|0|0|2|ratio|7fc00000", /* NaN */
      "1|0|0|2|ratio|7f800000", /* +Inf */
      "1|0|0|3|lbl|414",        /* odd hex */
      "1|0|0|3|lbl|410042",     /* embedded NUL */
      "1|0|0|0|flag|2",         /* invalid bool */
      "0|0|0|1|bad|5",          /* id == 0 */
      "1|2|0|1|node_no_own|5",  /* NODE owner == 0 */
  };
  for (size_t i = 0U; i < sizeof(kBadRecs) / sizeof(kBadRecs[0]); ++i) {
    CHECK(mt_var_persist_parse_record(kBadRecs[i], cstr_len(kBadRecs[i]),
                                      &rec_keep,
                                      &st) == MT_ERROR_INVALID_ARGUMENT);
    CHECK(rec_keep.id == good.items[0].id);
  }

  /* Buffer too small */
  char tiny[16];
  CHECK(mt_var_persist_format_text(&good, tiny, sizeof(tiny), nullptr) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_store_format_text(&store, tiny, sizeof(tiny), nullptr) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_var_store_parse_text(kV2, cstr_len(kV2), &store, &st) ==
        MT_ERROR_INVALID_ARGUMENT);
  assert_store_unchanged(&store, expect);
}

int main(void) {
  test_empty_and_validation();
  test_scopes_types_and_change_counter();
  test_rename_preserves_id_and_bindings();
  test_persistent_capacity_and_monotonic_ids();
  test_reset_scope_and_reset_one();
  test_atomic_error_invariance();
  test_deterministic_fnv_digest();
  test_persistent_snapshot_codec_and_roundtrip();
  test_persistent_negative_and_atomic_rollback();
  printf("EDITOR_VARS_OK slots=%u\n", (unsigned)MT_VAR_STORE_MAX);
  return 0;
}
