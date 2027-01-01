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

int main(void) {
  test_empty_and_validation();
  test_scopes_types_and_change_counter();
  test_rename_preserves_id_and_bindings();
  test_persistent_capacity_and_monotonic_ids();
  test_reset_scope_and_reset_one();
  test_atomic_error_invariance();
  test_deterministic_fnv_digest();
  printf("EDITOR_VARS_OK slots=%u\n", (unsigned)MT_VAR_STORE_MAX);
  return 0;
}
