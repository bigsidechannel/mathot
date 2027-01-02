#include <math.h>
#include <mathot/editor_hud.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "editor_hud failed at line %d: %s\n", __LINE__, #cond);  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

typedef struct {
  const char *locale;
} MockI18n;

static const char *mock_resolve_text(void *ud, const char *raw) {
  const MockI18n *loc = (const MockI18n *)ud;
  if (!loc || !raw)
    return raw;
  if (strcmp(raw, "@menu.score") == 0)
    return strcmp(loc->locale, "tr") == 0 ? "Puan" : "Score";
  return raw;
}

typedef struct {
  char text[MT_HUD_TEXT_MAX];
  float bar_value;
  float bar_min;
  float bar_max;
  float bar_ratio;
  bool visible;
  unsigned apply_count;
} MockWidget;

typedef struct {
  MockWidget widgets[8];
} MockUi;

static void mock_apply(const MtHudEvalOut *eval, void *ud) {
  MockUi *ui = (MockUi *)ud;
  if (!eval || !ui || eval->widget_id == 0U || eval->widget_id >= 8U)
    return;
  MockWidget *w = &ui->widgets[eval->widget_id];
  ++w->apply_count;
  if (eval->kind == MT_HUD_BIND_TEXT) {
    snprintf(w->text, sizeof(w->text), "%s", eval->text);
  } else if (eval->kind == MT_HUD_BIND_BAR) {
    w->bar_value = eval->bar_value;
    w->bar_min = eval->bar_min;
    w->bar_max = eval->bar_max;
    w->bar_ratio = eval->bar_ratio;
  } else if (eval->kind == MT_HUD_BIND_VISIBLE) {
    w->visible = eval->visible;
  }
}

static int test_text_bar_visible_and_rename(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t score_id = 0U;
  uint64_t hp_id = 0U;
  uint64_t shield_id = 0U;
  uint64_t tag_id = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "score",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(25)},
                      &score_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "hp",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_FLOAT,
                                   .initial_value = mt_var_value_float(75.0f)},
                      &hp_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "shield_on",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_BOOL,
                                   .initial_value = mt_var_value_bool(true)},
                      &shield_id) == MT_SUCCESS);
  MtVarValue tag_v;
  CHECK(mt_var_value_string("BOSS", &tag_v) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "phase",
                                   .scope = MT_VAR_SCOPE_PROJECT,
                                   .type = MT_VAR_STRING,
                                   .initial_value = tag_v},
                      &tag_id) == MT_SUCCESS);

  MtHudBindBank bank;
  mt_hud_bank_init(&bank);

  /* Widget 1: Text bound by stable ID with {value} template. */
  MtHudBinding b_text = {.widget_id = 1U,
                         .kind = MT_HUD_BIND_TEXT,
                         .var_id = score_id,
                         .format = "@menu.score: {value} pts"};
  CHECK(mt_hud_bank_set(&bank, &b_text) == MT_SUCCESS);

  /* Widget 2: Bar bound by stable ID with custom negative-to-positive range. */
  MtHudBinding b_bar = {
      .widget_id = 2U,
      .kind = MT_HUD_BIND_BAR,
      .var_id = hp_id,
      .bar_range = {.min_value = -25.0f, .max_value = 175.0f}};
  CHECK(mt_hud_bank_set(&bank, &b_bar) == MT_SUCCESS);

  /* Widget 3: Direct bool visibility (inverted) + text prefix without {value}.
   */
  MtHudBinding b_vis_bool = {.widget_id = 3U,
                             .kind = MT_HUD_BIND_VISIBLE,
                             .var_id = shield_id,
                             .vis_mode = MT_HUD_VIS_BOOL,
                             .invert_bool = true};
  MtHudBinding b_vis_txt = {.widget_id = 3U,
                            .kind = MT_HUD_BIND_TEXT,
                            .var_id = shield_id,
                            .format = "Shield"};
  CHECK(mt_hud_bank_set(&bank, &b_vis_bool) == MT_SUCCESS);
  CHECK(mt_hud_bank_set(&bank, &b_vis_txt) == MT_SUCCESS);

  /* Widget 4: Comparison visibility on string variable. */
  MtHudBinding b_vis_cmp = {.widget_id = 4U,
                            .kind = MT_HUD_BIND_VISIBLE,
                            .var_id = tag_id,
                            .vis_mode = MT_HUD_VIS_COMPARE,
                            .cmp_type = MT_VAR_STRING,
                            .cmp_op = MT_RULE_CMP_EQ,
                            .cmp_string = "BOSS"};
  CHECK(mt_hud_bank_set(&bank, &b_vis_cmp) == MT_SUCCESS);

  /* Widget 5: Comparison visibility on float variable. */
  MtHudBinding b_low_hp = {.widget_id = 5U,
                           .kind = MT_HUD_BIND_VISIBLE,
                           .var_id = hp_id,
                           .vis_mode = MT_HUD_VIS_COMPARE,
                           .cmp_type = MT_VAR_FLOAT,
                           .cmp_op = MT_RULE_CMP_LE,
                           .cmp_float = 25.0f};
  CHECK(mt_hud_bank_set(&bank, &b_low_hp) == MT_SUCCESS);

  MockI18n i18n = {.locale = "en"};
  const MtHudEvalHooks hooks = {.resolve_text = mock_resolve_text,
                                .user_data = &i18n};
  MockUi ui = {0};

  CHECK(mt_hud_bank_eval_all(&bank, &store, &hooks, mock_apply, &ui) == 6U);
  CHECK(bank.diag_count == 0U);
  CHECK(strcmp(ui.widgets[1].text, "Score: 25 pts") == 0);
  CHECK(fabsf(ui.widgets[2].bar_ratio - 0.5f) < 1e-5f);
  CHECK(fabsf(ui.widgets[2].bar_value - 75.0f) < 1e-5f);
  CHECK(ui.widgets[3].visible == false);
  CHECK(strcmp(ui.widgets[3].text, "Shield true") == 0);
  CHECK(ui.widgets[4].visible == true);
  CHECK(ui.widgets[5].visible == false);

  /* Rename variables and mutate values -> ID-based bindings MUST survive! */
  CHECK(mt_var_rename(&store, score_id, "points_total") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, hp_id, "vitality") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, shield_id, "barrier_active") == MT_SUCCESS);
  CHECK(mt_var_rename(&store, tag_id, "stage_tag") == MT_SUCCESS);

  CHECK(mt_var_set(&store, score_id, mt_var_value_int64(140)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, hp_id, mt_var_value_float(10.0f)) == MT_SUCCESS);
  CHECK(mt_var_set(&store, shield_id, mt_var_value_bool(false)) == MT_SUCCESS);
  MtVarValue next_tag;
  CHECK(mt_var_value_string("CLEAR", &next_tag) == MT_SUCCESS);
  CHECK(mt_var_set(&store, tag_id, next_tag) == MT_SUCCESS);

  i18n.locale = "tr";
  CHECK(mt_hud_bank_eval_all(&bank, &store, &hooks, mock_apply, &ui) == 6U);
  CHECK(bank.diag_count == 0U);
  CHECK(strcmp(ui.widgets[1].text, "Puan: 140 pts") == 0);
  CHECK(fabsf(ui.widgets[2].bar_ratio - ((10.0f + 25.0f) / 200.0f)) < 1e-5f);
  CHECK(ui.widgets[3].visible == true);
  CHECK(strcmp(ui.widgets[3].text, "Shield false") == 0);
  CHECK(ui.widgets[4].visible == false);
  CHECK(ui.widgets[5].visible == true);

  /* Bar clamping below min and above max. */
  CHECK(mt_var_set(&store, hp_id, mt_var_value_float(-999.0f)) == MT_SUCCESS);
  CHECK(mt_hud_bank_eval_all(&bank, &store, &hooks, mock_apply, &ui) == 6U);
  CHECK(fabsf(ui.widgets[2].bar_ratio - 0.0f) < 1e-5f);
  CHECK(fabsf(ui.widgets[2].bar_value - (-25.0f)) < 1e-5f);

  CHECK(mt_var_set(&store, hp_id, mt_var_value_float(500.0f)) == MT_SUCCESS);
  CHECK(mt_hud_bank_eval_all(&bank, &store, &hooks, mock_apply, &ui) == 6U);
  CHECK(fabsf(ui.widgets[2].bar_ratio - 1.0f) < 1e-5f);
  CHECK(fabsf(ui.widgets[2].bar_value - 175.0f) < 1e-5f);

  return 0;
}

static int test_legacy_upgrade_and_v2_codec(void) {
  MtVarStore store;
  mt_var_store_init(&store);
  uint64_t score_id = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "score",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(40)},
                      &score_id) == MT_SUCCESS);

  MtHudBindBank bank;
  mt_hud_bank_init(&bank);

  /* Non-bind action is ignored cleanly. */
  CHECK(mt_hud_bank_upgrade_legacy(
            &bank,
            (MtHudLegacySpec){.widget_id = 1U,
                              .widget_kind = MT_HUD_LEGACY_LABEL,
                              .action = "continue"},
            &store) == MT_SUCCESS);
  CHECK(bank.count == 0U);

  /* Upgrade legacy bind:score on a label before ID resolution, then resolve. */
  CHECK(mt_hud_bank_upgrade_legacy(
            &bank,
            (MtHudLegacySpec){.widget_id = 1U,
                              .widget_kind = MT_HUD_LEGACY_LABEL,
                              .action = "bind:score"},
            nullptr) == MT_SUCCESS);
  CHECK(bank.count == 1U);
  const MtHudBinding *lbl_b = mt_hud_bank_find(&bank, 1U, MT_HUD_BIND_TEXT);
  CHECK(lbl_b != nullptr && lbl_b->var_id == 0U &&
        strcmp(lbl_b->var_name, "score") == 0);
  CHECK(mt_hud_bank_resolve_ids(&bank, &store) == 1U);
  CHECK(lbl_b->var_id == score_id);

  /* Upgrade legacy bind:score on a bar with immediate store pinning. */
  CHECK(mt_hud_bank_upgrade_legacy(
            &bank,
            (MtHudLegacySpec){
                .widget_id = 2U,
                .widget_kind = MT_HUD_LEGACY_BAR,
                .action = "bind:score",
                .bar_range = {.min_value = 0.0f, .max_value = 80.0f}},
            &store) == MT_SUCCESS);
  CHECK(bank.count == 3U);

  /* Rename score after upgrade -> bindings stay pinned by ID. */
  CHECK(mt_var_rename(&store, score_id, "renamed_score") == MT_SUCCESS);
  CHECK(mt_var_set(&store, score_id, mt_var_value_int64(60)) == MT_SUCCESS);

  MockI18n i18n = {.locale = "en"};
  const MtHudEvalHooks hooks = {.resolve_text = mock_resolve_text,
                                .user_data = &i18n};
  MockUi ui = {0};
  CHECK(mt_hud_bank_eval_all(&bank, &store, &hooks, mock_apply, &ui) == 3U);
  CHECK(strcmp(ui.widgets[1].text, "Score 60") == 0);
  CHECK(strcmp(ui.widgets[2].text, "Score 60") == 0);
  CHECK(fabsf(ui.widgets[2].bar_ratio - 0.75f) < 1e-5f);

  /* Format & parse roundtrip for all binding kinds. */
  const MtHudBinding samples[4] = {
      {.widget_id = 10U,
       .kind = MT_HUD_BIND_TEXT,
       .var_id = 7U,
       .var_name = "coins",
       .format = "Coins: {value}"},
      {.widget_id = 11U,
       .kind = MT_HUD_BIND_BAR,
       .var_id = 8U,
       .var_name = "hp",
       .bar_range = {.min_value = -10.0f, .max_value = 90.0f}},
      {.widget_id = 12U,
       .kind = MT_HUD_BIND_VISIBLE,
       .var_id = 9U,
       .var_name = "ready",
       .vis_mode = MT_HUD_VIS_BOOL,
       .invert_bool = true},
      {.widget_id = 13U,
       .kind = MT_HUD_BIND_VISIBLE,
       .var_id = 10U,
       .var_name = "ammo",
       .vis_mode = MT_HUD_VIS_COMPARE,
       .cmp_type = MT_VAR_INT64,
       .cmp_op = MT_RULE_CMP_GT,
       .cmp_int = 0},
  };
  MtHudBindBank a_bank;
  MtHudBindBank b_bank;
  mt_hud_bank_init(&a_bank);
  mt_hud_bank_init(&b_bank);
  for (size_t i = 0U; i < 4U; ++i) {
    char line[256];
    size_t len = 0U;
    CHECK(mt_hud_format_binding(&samples[i], (MtHudTextOut){.buf = line,
                                                            .cap = sizeof(line),
                                                            .out_len = &len}) ==
          MT_SUCCESS);
    CHECK(len > 0U && strlen(line) == len);
    MtHudBinding parsed = {0};
    CHECK(mt_hud_parse_binding(line, &parsed) == MT_SUCCESS);
    CHECK(mt_hud_bank_set(&a_bank, &samples[i]) == MT_SUCCESS);
    CHECK(mt_hud_bank_set(&b_bank, &parsed) == MT_SUCCESS);
  }
  CHECK(mt_hud_bank_hash(&a_bank, 14695981039346656037ULL) ==
        mt_hud_bank_hash(&b_bank, 14695981039346656037ULL));

  return 0;
}

static int test_negative_paths_and_capacity(void) {
  MtVarStore store;
  mt_var_store_init(&store);

  uint64_t str_id = 0U;
  uint64_t int_id = 0U;
  uint64_t bool_id = 0U;
  MtVarValue sv;
  CHECK(mt_var_value_string("hero", &sv) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "hero_name",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_STRING,
                                   .initial_value = sv},
                      &str_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "ammo",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_INT64,
                                   .initial_value = mt_var_value_int64(5)},
                      &int_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.name = "alive",
                                   .scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_BOOL,
                                   .initial_value = mt_var_value_bool(true)},
                      &bool_id) == MT_SUCCESS);

  /* 1. Invalid bar ranges (max <= min, NaN, +Inf, -Inf) rejected cleanly. */
  CHECK(!mt_hud_bar_range_valid((MtHudBarRange){10.0f, 10.0f}));
  CHECK(!mt_hud_bar_range_valid((MtHudBarRange){20.0f, 10.0f}));
  CHECK(!mt_hud_bar_range_valid((MtHudBarRange){NAN, 100.0f}));
  CHECK(!mt_hud_bar_range_valid((MtHudBarRange){0.0f, INFINITY}));
  CHECK(!mt_hud_bar_range_valid((MtHudBarRange){-INFINITY, 1.0f}));

  MtHudBindBank bank;
  mt_hud_bank_init(&bank);
  MtHudBinding bad_bar = {
      .widget_id = 1U,
      .kind = MT_HUD_BIND_BAR,
      .var_id = int_id,
      .bar_range = {.min_value = 50.0f, .max_value = 50.0f}};
  CHECK(mt_hud_bank_set(&bank, &bad_bar) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bank.count == 0U && bank.diag_count == 1U &&
        bank.diags[0].diag_kind == MT_HUD_DIAG_INVALID_RANGE);

  /* Direct eval of invalid bar range yields safe fallback ratio 0.0f, no NaN.
   */
  MtHudEvalOut out = {.bar_ratio = 0.9f, .ok = true};
  MtHudDiag diag = {0};
  CHECK(mt_hud_eval_binding(&bad_bar, &store, nullptr, &out, &diag) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(!out.ok && out.bar_ratio == 0.0f &&
        diag.diag_kind == MT_HUD_DIAG_INVALID_RANGE);

  /* 2. Missing / deleted variable ID emits MT_HUD_DIAG_MISSING_VAR. */
  MtHudBinding missing_b = {.widget_id = 2U,
                            .kind = MT_HUD_BIND_TEXT,
                            .var_id = 9999U,
                            .format = "Val: {value}"};
  CHECK(mt_hud_bank_set(&bank, &missing_b) == MT_SUCCESS);

  /* 3. Type mismatches: bar on string, bar on bool, bool-vis on int, cmp-vis
   * wrong type. */
  MtHudBinding bar_on_str = {.widget_id = 3U,
                             .kind = MT_HUD_BIND_BAR,
                             .var_id = str_id,
                             .bar_range = {0.0f, 100.0f}};
  MtHudBinding bar_on_bool = {.widget_id = 4U,
                              .kind = MT_HUD_BIND_BAR,
                              .var_id = bool_id,
                              .bar_range = {0.0f, 1.0f}};
  MtHudBinding vis_bool_on_int = {.widget_id = 5U,
                                  .kind = MT_HUD_BIND_VISIBLE,
                                  .var_id = int_id,
                                  .vis_mode = MT_HUD_VIS_BOOL};
  MtHudBinding vis_cmp_mismatch = {.widget_id = 6U,
                                   .kind = MT_HUD_BIND_VISIBLE,
                                   .var_id = str_id,
                                   .vis_mode = MT_HUD_VIS_COMPARE,
                                   .cmp_type = MT_VAR_INT64,
                                   .cmp_op = MT_RULE_CMP_EQ,
                                   .cmp_int = 1};
  /* One valid binding alongside broken ones must still evaluate cleanly! */
  MtHudBinding ok_text = {.widget_id = 7U,
                          .kind = MT_HUD_BIND_TEXT,
                          .var_id = int_id,
                          .format = "Ammo {value}"};
  CHECK(mt_hud_bank_set(&bank, &bar_on_str) == MT_SUCCESS);
  CHECK(mt_hud_bank_set(&bank, &bar_on_bool) == MT_SUCCESS);
  CHECK(mt_hud_bank_set(&bank, &vis_bool_on_int) == MT_SUCCESS);
  CHECK(mt_hud_bank_set(&bank, &vis_cmp_mismatch) == MT_SUCCESS);
  CHECK(mt_hud_bank_set(&bank, &ok_text) == MT_SUCCESS);

  MockUi ui = {0};
  CHECK(mt_hud_bank_eval_all(&bank, &store, nullptr, mock_apply, &ui) == 1U);
  CHECK(strcmp(ui.widgets[7].text, "Ammo 5") == 0);
  CHECK(bank.diag_count == 5U);
  CHECK(bank.diags[0].diag_kind == MT_HUD_DIAG_MISSING_VAR);
  CHECK(bank.diags[1].diag_kind == MT_HUD_DIAG_TYPE_MISMATCH);
  CHECK(bank.diags[2].diag_kind == MT_HUD_DIAG_TYPE_MISMATCH);
  CHECK(bank.diags[3].diag_kind == MT_HUD_DIAG_TYPE_MISMATCH);
  CHECK(bank.diags[4].diag_kind == MT_HUD_DIAG_TYPE_MISMATCH);

  /* Deleting the variable mid-run triggers MISSING_VAR safely without crash. */
  CHECK(mt_var_remove(&store, int_id) == MT_SUCCESS);
  CHECK(mt_hud_eval_binding(&ok_text, &store, nullptr, &out, &diag) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(!out.ok && diag.diag_kind == MT_HUD_DIAG_MISSING_VAR);

  /* 4. Capacity overflow leaves existing bank intact and records OVERFLOW. */
  MtHudBindBank full;
  mt_hud_bank_init(&full);
  for (uint32_t i = 1U; i <= MT_HUD_BIND_MAX; ++i) {
    MtHudBinding b = {.widget_id = i,
                      .kind = MT_HUD_BIND_TEXT,
                      .var_id = bool_id,
                      .format = "{value}"};
    CHECK(mt_hud_bank_set(&full, &b) == MT_SUCCESS);
  }
  const uint64_t hash_before = mt_hud_bank_hash(&full, 14695981039346656037ULL);
  MtHudBinding extra = {.widget_id = MT_HUD_BIND_MAX + 1U,
                        .kind = MT_HUD_BIND_TEXT,
                        .var_id = bool_id,
                        .format = "{value}"};
  CHECK(mt_hud_bank_set(&full, &extra) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(full.count == (size_t)MT_HUD_BIND_MAX);
  CHECK(full.diag_count == 1U &&
        full.diags[0].diag_kind == MT_HUD_DIAG_OVERFLOW);
  CHECK(mt_hud_bank_hash(&full, 14695981039346656037ULL) == hash_before);

  /* Replacing an existing (widget_id, kind) at full capacity succeeds. */
  MtHudBinding replace_first = {.widget_id = 1U,
                                .kind = MT_HUD_BIND_TEXT,
                                .var_id = str_id,
                                .format = "Name: {value}"};
  CHECK(mt_hud_bank_set(&full, &replace_first) == MT_SUCCESS);
  CHECK(full.count == (size_t)MT_HUD_BIND_MAX);
  CHECK(mt_hud_bank_remove_widget(&full, 1U) == 1U);
  CHECK(full.count == (size_t)MT_HUD_BIND_MAX - 1U);

  /* Atomic rollback on legacy bar upgrade when only 1 slot remains (bar needs
   * 2 slots: bar + text). Bank items and count must stay completely unchanged.
   */
  const uint64_t hash_63 = mt_hud_bank_hash(&full, 14695981039346656037ULL);
  CHECK(mt_hud_bank_upgrade_legacy(
            &full,
            (MtHudLegacySpec){
                .widget_id = 900U,
                .widget_kind = MT_HUD_LEGACY_BAR,
                .action = "bind:score",
                .bar_range = {.min_value = 0.0f, .max_value = 100.0f}},
            &store) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(full.count == (size_t)MT_HUD_BIND_MAX - 1U);
  CHECK(mt_hud_bank_find(&full, 900U, MT_HUD_BIND_BAR) == nullptr);
  CHECK(mt_hud_bank_find(&full, 900U, MT_HUD_BIND_TEXT) == nullptr);
  CHECK(mt_hud_bank_hash(&full, 14695981039346656037ULL) == hash_63);
  /* Invalid legacy bind var name, widget_id=0, & out-of-range kind leave bank
   * untouched. */
  CHECK(mt_hud_bank_upgrade_legacy(
            &full,
            (MtHudLegacySpec){.widget_id = 901U,
                              .widget_kind = MT_HUD_LEGACY_LABEL,
                              .action = "bind:123bad"},
            &store) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_hud_bank_upgrade_legacy(
            &full,
            (MtHudLegacySpec){.widget_id = 0U,
                              .widget_kind = MT_HUD_LEGACY_LABEL,
                              .action = "bind:score"},
            &store) == MT_ERROR_INVALID_ARGUMENT);
  MtHudLegacySpec bad_kind_spec = {.widget_id = 902U,
                                   .widget_kind = MT_HUD_LEGACY_LABEL,
                                   .action = "bind:score"};
  const int raw_bad_kind = 99;
  memcpy(&bad_kind_spec.widget_kind, &raw_bad_kind,
         sizeof(bad_kind_spec.widget_kind));
  CHECK(mt_hud_bank_upgrade_legacy(&full, bad_kind_spec, &store) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_hud_bank_hash(&full, 14695981039346656037ULL) == hash_63);

  /* 5. Malformed bind= lines rejected without mutating output struct. */
  static const char *const kBadLines[] = {
      "widget=1|text|1|a|0|x",
      "bind=0|text|1|a|0|x",
      "bind=1|unknown|1|a|0|x",
      "bind=1|text|0||0|x",
      "bind=1|bar|1|hp|0|10|10",
      "bind=1|bar|1|hp|0|nan|100",
      "bind=1|bar|1|hp|0|0|inf",
      "bind=1|visible|1|flag|0|bool|2",
      "bind=1|visible|1|tag|0|cmp|string|<|abc",
      "bind=1|visible|1|hp|0|cmp|float|==|nan",
      "bind=1|text|1|a|0|bad|pipe",
  };
  for (size_t i = 0U; i < sizeof(kBadLines) / sizeof(kBadLines[0]); ++i) {
    MtHudBinding sentinel = {
        .widget_id = 77U, .kind = MT_HUD_BIND_TEXT, .var_id = 5U};
    CHECK(mt_hud_parse_binding(kBadLines[i], &sentinel) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(sentinel.widget_id == 77U && sentinel.var_id == 5U);
  }

  return 0;
}

int main(void) {
  if (test_text_bar_visible_and_rename() != 0 ||
      test_legacy_upgrade_and_v2_codec() != 0 ||
      test_negative_paths_and_capacity() != 0)
    return 1;
  printf("EDITOR_HUD_OK cap=%u diags=%u v2_codec=1 rename=1 negative=1\n",
         (unsigned)MT_HUD_BIND_MAX, (unsigned)MT_HUD_DIAG_MAX);
  return 0;
}
