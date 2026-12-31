#include "check.h"
#include <mathot/editor.h>
#include <mathot/mathot.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  char *data;
  size_t cap;
} TestBuf;

static void copy_str(TestBuf out, const char *src) {
  if (!out.data || out.cap == 0U)
    return;
  size_t i = 0U;
  while (src && src[i] != '\0' && i + 1U < out.cap) {
    out.data[i] = src[i];
    ++i;
  }
  out.data[i] = '\0';
}

typedef struct {
  unsigned char val;
  size_t len;
} TestFill;

static void fill_bytes(void *dst, TestFill spec) {
  unsigned char *p = (unsigned char *)dst;
  for (size_t i = 0U; i < spec.len; ++i)
    p[i] = spec.val;
}

static bool bytes_equal(const void *lhs, const void *rhs, size_t n) {
  const unsigned char *a = (const unsigned char *)lhs;
  const unsigned char *b = (const unsigned char *)rhs;
  for (size_t i = 0U; i < n; ++i) {
    if (a[i] != b[i])
      return false;
  }
  return true;
}

static void append_str(TestBuf out, size_t *pos, const char *src) {
  while (*src != '\0' && *pos + 1U < out.cap) {
    out.data[*pos] = *src;
    ++(*pos);
    ++src;
  }
  out.data[*pos] = '\0';
}

static void append_hex64(TestBuf out, size_t *pos, uint64_t val) {
  static const char kHex[] = "0123456789abcdef";
  for (int shift = 60; shift >= 0 && *pos + 1U < out.cap; shift -= 4) {
    out.data[*pos] = kHex[(val >> (unsigned)shift) & 0xFU];
    ++(*pos);
  }
  out.data[*pos] = '\0';
}

static void append_u32_dec(TestBuf out, size_t *pos, uint32_t val) {
  char digits[16];
  size_t n = 0U;
  do {
    digits[n++] = (char)('0' + (int)(val % 10U));
    val /= 10U;
  } while (val != 0U && n < sizeof digits);
  while (n > 0U && *pos + 1U < out.cap)
    out.data[(*pos)++] = digits[--n];
  out.data[*pos] = '\0';
}

static void build_rules_doc(TestBuf out, const char *header, uint64_t checksum,
                            const char *body) {
  size_t pos = 0U;
  out.data[0] = '\0';
  append_str(out, &pos, header);
  append_str(out, &pos, "\nchecksum=");
  append_hex64(out, &pos, checksum);
  append_str(out, &pos, "\n");
  append_str(out, &pos, body);
}

static void make_var_assign(TestBuf out, int idx) {
  size_t pos = 0U;
  out.data[0] = '\0';
  append_str(out, &pos, "v");
  append_u32_dec(out, &pos, (uint32_t)idx);
  append_str(out, &pos, "=");
  append_u32_dec(out, &pos, (uint32_t)(idx + 1));
}

/** @brief Headless mock runtime backing the 16 canonical rule hosts. */
typedef struct {
  int64_t score;      /**< Accumulated score. */
  int64_t vars[16];   /**< Rule variable slots. */
  int64_t node_x[16]; /**< Micro-fixed node X coordinates. */
  int64_t node_y[16]; /**< Micro-fixed node Y coordinates. */
  bool visible[16];   /**< Node visibility flags. */
  bool collide[16];   /**< Per-rule overlap answers. */
  bool timer[16];     /**< Per-rule timer answers. */
  int audio_plays;    /**< rule_play_audio call count. */
  int scene_switches; /**< rule_switch_scene call count. */
  int fsm_triggers;   /**< rule_fsm_trigger call count. */
  int script_calls;   /**< rule_call_script call count. */
  int move_calls;     /**< rule_move call count. */
  int collect_calls;  /**< rule_collect call count. */
} MockRt;

/** @brief Input direction and delta time for one rules_step invocation. */
typedef struct {
  int dx;    /**< Horizontal input direction. */
  int dy;    /**< Vertical input direction. */
  int dt_ms; /**< Elapsed milliseconds. */
} StepIn;

static MtResult mock_add_score(void *ud, const int64_t *args, size_t argc,
                               int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  m->score += args[0];
  *out_ret = m->score;
  return MT_SUCCESS;
}

static MtResult mock_get_score(void *ud, const int64_t *args, size_t argc,
                               int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  (void)args;
  if (!m || argc != 0U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = m->score;
  return MT_SUCCESS;
}

static MtResult mock_move(void *ud, const int64_t *args, size_t argc,
                          int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 4U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->move_calls;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_collect(void *ud, const int64_t *args, size_t argc,
                             int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->collect_calls;
  const int idx = (int)args[0];
  if (idx >= 0 && idx < 16)
    m->visible[idx] = false;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_set_visible(void *ud, const int64_t *args, size_t argc,
                                 int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  if (idx >= 0 && idx < 16)
    m->visible[idx] = args[1] != 0;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_node_x(void *ud, const int64_t *args, size_t argc,
                            int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  *out_ret = (idx >= 0 && idx < 16) ? m->node_x[idx] : 0;
  return MT_SUCCESS;
}

static MtResult mock_node_y(void *ud, const int64_t *args, size_t argc,
                            int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  *out_ret = (idx >= 0 && idx < 16) ? m->node_y[idx] : 0;
  return MT_SUCCESS;
}

static MtResult mock_set_pos(void *ud, const int64_t *args, size_t argc,
                             int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  if (idx >= 0 && idx < 16) {
    m->node_x[idx] = args[1];
    m->node_y[idx] = args[2];
  }
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_var_get(void *ud, const int64_t *args, size_t argc,
                             int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  *out_ret = (idx >= 0 && idx < 16) ? m->vars[idx] : 0;
  return MT_SUCCESS;
}

static MtResult mock_var_set(void *ud, const int64_t *args, size_t argc,
                             int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  if (idx >= 0 && idx < 16)
    m->vars[idx] = args[1];
  *out_ret = args[1];
  return MT_SUCCESS;
}

static MtResult mock_play_audio(void *ud, const int64_t *args, size_t argc,
                                int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->audio_plays;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_switch_scene(void *ud, const int64_t *args, size_t argc,
                                  int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->scene_switches;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_fsm_trigger(void *ud, const int64_t *args, size_t argc,
                                 int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->fsm_triggers;
  *out_ret = 1;
  return MT_SUCCESS;
}

static MtResult mock_collide_enter(void *ud, const int64_t *args, size_t argc,
                                   int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  *out_ret = (idx >= 0 && idx < 16 && m->collide[idx]) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult mock_timer_tick(void *ud, const int64_t *args, size_t argc,
                                int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 3U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  const int idx = (int)args[0];
  *out_ret = (idx >= 0 && idx < 16 && m->timer[idx]) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult mock_call_script(void *ud, const int64_t *args, size_t argc,
                                 int64_t *out_ret) {
  MockRt *m = (MockRt *)ud;
  if (!m || !args || argc != 1U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ++m->script_calls;
  *out_ret = 1;
  return MT_SUCCESS;
}

static size_t mock_hosts(MtVm2HostBinding *out, size_t cap) {
  static const MtVmHostFn kFns[MT_RULES_BRIDGE_HOST_COUNT] = {
      mock_add_score,   mock_get_score,     mock_move,       mock_collect,
      mock_set_visible, mock_node_x,        mock_node_y,     mock_set_pos,
      mock_var_get,     mock_var_set,       mock_play_audio, mock_switch_scene,
      mock_fsm_trigger, mock_collide_enter, mock_timer_tick, mock_call_script};
  const size_t n = mt_rules_bridge_host_specs(out, cap);
  for (size_t i = 0U; out && i < cap && i < n; ++i)
    out[i].fn = kFns[i];
  return n;
}

static MtResult run_rules(const char *code, MockRt *rt, StepIn in,
                          int64_t *out_result) {
  MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
  const size_t hn = mock_hosts(hosts, MT_RULES_BRIDGE_HOST_COUNT);
  if (hn != (size_t)MT_RULES_BRIDGE_HOST_COUNT)
    return MT_ERROR_INVALID_ARGUMENT;
  MtVm2Program *prog = calloc(1U, sizeof *prog);
  MtVm2State *vm = calloc(1U, sizeof *vm);
  if (!prog || !vm) {
    free(prog);
    free(vm);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  MtScript2Error err = {0};
  MtResult res = mt_script2_compile(code, hosts, hn, prog, &err);
  if (res == MT_SUCCESS) {
    const int64_t args[3] = {in.dx, in.dy, in.dt_ms};
    const MtVm2Context ctx = {
        .hosts = hosts, .host_count = hn, .user_data = rt};
    res = mt_vm2_call(
        vm, prog, &ctx, mt_vm2_sandbox_default(),
        (MtVm2CallSpec){.name = "rules_step", .args = args, .arg_count = 3U});
    if (res == MT_SUCCESS && out_result)
      *out_result = vm->result;
  }
  free(vm);
  free(prog);
  return res;
}

static void check_script_paths(void) {
  CHECK(mt_rules_validate_script_path("scripts/main.mt2"));
  CHECK(mt_rules_validate_script_path("a.mtscript"));
  CHECK(mt_rules_validate_script_path("dir/sub/rule.mt2"));
  CHECK(!mt_rules_validate_script_path(NULL));
  CHECK(!mt_rules_validate_script_path(""));
  CHECK(!mt_rules_validate_script_path("/abs/main.mt2"));
  CHECK(!mt_rules_validate_script_path("\\abs\\main.mt2"));
  CHECK(!mt_rules_validate_script_path("c:/main.mt2"));
  CHECK(!mt_rules_validate_script_path("../main.mt2"));
  CHECK(!mt_rules_validate_script_path("a/../main.mt2"));
  CHECK(!mt_rules_validate_script_path("a|b.mt2"));
  CHECK(!mt_rules_validate_script_path("a\tb.mt2"));
  CHECK(!mt_rules_validate_script_path("main.txt"));
  CHECK(!mt_rules_validate_script_path(".mt2"));
  CHECK(!mt_rules_validate_script_path("dir/"));
  CHECK(!mt_rules_validate_script_path("a//b.mt2"));
  char long_path[MT_RULES_SCRIPT_PATH_MAX + 8];
  fill_bytes(long_path, (TestFill){.val = 'a', .len = sizeof long_path});
  long_path[sizeof long_path - 1U] = '\0';
  CHECK(!mt_rules_validate_script_path(long_path));
}

static void check_script_call_roundtrip(void) {
  MtRuleScriptCall call = {0};
  copy_str((TestBuf){call.script_path, sizeof call.script_path},
           "scripts/main.mt2");
  copy_str((TestBuf){call.func_name, sizeof call.func_name}, "on_hit");
  call.arg_count = 8U;
  call.args[0] = (MtRuleScriptArg){.kind = MT_RULE_ARG_INT, .value = -42};
  call.args[1] = (MtRuleScriptArg){.kind = MT_RULE_ARG_INT, .value = INT64_MIN};
  call.args[2] = (MtRuleScriptArg){.kind = MT_RULE_ARG_BOOL, .value = 1};
  call.args[3] = (MtRuleScriptArg){.kind = MT_RULE_ARG_BOOL, .value = 0};
  call.args[4] = (MtRuleScriptArg){.kind = MT_RULE_ARG_FIXED, .value = 1500000};
  call.args[5] = (MtRuleScriptArg){.kind = MT_RULE_ARG_FIXED, .value = -250000};
  call.args[6] = (MtRuleScriptArg){.kind = MT_RULE_ARG_FIXED, .value = 0};
  call.args[7] = (MtRuleScriptArg){.kind = MT_RULE_ARG_SOURCE_ID};
  char buf[512];
  size_t len = 0U;
  CHECK(mt_rules_format_script_call(
            &call,
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(len > 0U && buf[len] == '\0');
  CHECK(strcmp(buf, "scripts/main.mt2#on_hit(-42, -9223372036854775808, true, "
                    "false, 1.5, -0.25, 0.0, $source_id)") == 0);

  MtRuleScriptCall back = {0};
  CHECK(mt_rules_parse_script_call(buf, &back) == MT_SUCCESS);
  CHECK(back.arg_count == 8U);
  CHECK(strcmp(back.script_path, "scripts/main.mt2") == 0);
  CHECK(strcmp(back.func_name, "on_hit") == 0);
  CHECK(back.args[0].kind == MT_RULE_ARG_INT && back.args[0].value == -42);
  CHECK(back.args[1].kind == MT_RULE_ARG_INT &&
        back.args[1].value == INT64_MIN);
  CHECK(back.args[2].kind == MT_RULE_ARG_BOOL && back.args[2].value == 1);
  CHECK(back.args[3].kind == MT_RULE_ARG_BOOL && back.args[3].value == 0);
  CHECK(back.args[4].kind == MT_RULE_ARG_FIXED &&
        back.args[4].value == 1500000);
  CHECK(back.args[5].kind == MT_RULE_ARG_FIXED &&
        back.args[5].value == -250000);
  CHECK(back.args[6].kind == MT_RULE_ARG_FIXED && back.args[6].value == 0);
  CHECK(back.args[7].kind == MT_RULE_ARG_SOURCE_ID);

  MtRuleScriptCall vars = {0};
  copy_str((TestBuf){vars.script_path, sizeof vars.script_path}, "a.mt2");
  copy_str((TestBuf){vars.func_name, sizeof vars.func_name}, "f");
  vars.arg_count = 5U;
  vars.args[0] = (MtRuleScriptArg){.kind = MT_RULE_ARG_SCORE};
  vars.args[1] = (MtRuleScriptArg){.kind = MT_RULE_ARG_DX};
  vars.args[2] = (MtRuleScriptArg){.kind = MT_RULE_ARG_DY};
  vars.args[3] = (MtRuleScriptArg){.kind = MT_RULE_ARG_TARGET_ID};
  vars.args[4] = (MtRuleScriptArg){.kind = MT_RULE_ARG_VAR};
  copy_str((TestBuf){vars.args[4].var_name, sizeof vars.args[4].var_name},
           "keys_1");
  CHECK(mt_rules_format_script_call(
            &vars,
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(strcmp(buf, "a.mt2#f($score, $dx, $dy, $target_id, $var:keys_1)") == 0);
  CHECK(mt_rules_parse_script_call(buf, &back) == MT_SUCCESS);
  CHECK(back.arg_count == 5U && back.args[3].kind == MT_RULE_ARG_TARGET_ID &&
        back.args[4].kind == MT_RULE_ARG_VAR &&
        strcmp(back.args[4].var_name, "keys_1") == 0);

  MtRuleScriptCall empty = {0};
  copy_str((TestBuf){empty.script_path, sizeof empty.script_path}, "a.mt2");
  copy_str((TestBuf){empty.func_name, sizeof empty.func_name}, "f");
  CHECK(mt_rules_format_script_call(
            &empty,
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(strcmp(buf, "a.mt2#f()") == 0);
  CHECK(mt_rules_parse_script_call(buf, &back) == MT_SUCCESS &&
        back.arg_count == 0U);

  /* Rejections. */
  CHECK(mt_rules_parse_script_call(NULL, &back) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1,)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(,1)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1,,2)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1,2,3,4,5,6,7,8,9)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(9223372036854775808)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1.1234567)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#1bad(1)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1) x", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2f(1)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f($var:1x)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(nope)", &back) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_script_call("a.mt2#f(1)|", &back) ==
        MT_ERROR_INVALID_ARGUMENT);

  char tiny[8];
  CHECK(mt_rules_format_script_call(&call, (MtRuleTextOut){.buf = tiny,
                                                           .cap = sizeof tiny,
                                                           .out_len = &len}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(tiny[0] == '\0' && len == 0U);
  CHECK(mt_rules_format_script_call(
            NULL,
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static void check_rules_text_roundtrip(void) {
  MtRuleEntry rules[3] = {0};
  rules[0] = (MtRuleEntry){.trigger = MT_RULE_TRIG_INPUT,
                           .effect = MT_RULE_ACT_MOVE,
                           .source_id = 4,
                           .speed = 3.0f};
  rules[1] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                           .effect = MT_RULE_ACT_PLAY_AUDIO,
                           .source_id = 1,
                           .target_id = 2,
                           .speed = 0.0f};
  copy_str((TestBuf){rules[1].payload, sizeof rules[1].payload},
           "assets/tone2.wav");
  rules[2] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                           .effect = MT_RULE_ACT_SWITCH_SCENE,
                           .interval_ms = 500U,
                           .speed = 6.0f};
  copy_str((TestBuf){rules[2].payload, sizeof rules[2].payload}, "restart");

  char buf[4096];
  size_t len = 0U;
  uint32_t version = 0U;
  CHECK(mt_rules_format_text(
            rules, 3U,
            (MtRuleFormatOpts){.force_v2 = false, .out_version = &version},
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(version == 1U && len > 0U);
  CHECK(strncmp(buf, "mathot-rules-v1\nchecksum=", 25) == 0);
  CHECK(strstr(buf, "|1|1|2|0.0000|0|assets/tone2.wav\n") != NULL);
  CHECK(strstr(buf, "|0|0|6.0000|500|restart\n") != NULL);

  MtRuleEntry parsed[MT_RULES_MAX];
  size_t count = 0U;
  uint32_t pver = 0U;
  CHECK(mt_rules_parse_text(buf, len,
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_SUCCESS);
  CHECK(count == 3U && pver == 1U);
  CHECK(parsed[0].effect == MT_RULE_ACT_MOVE && parsed[0].source_id == 4U);
  CHECK(fabsf(parsed[0].speed - 3.0f) < 1e-6f);
  CHECK(strcmp(parsed[1].payload, "assets/tone2.wav") == 0);
  CHECK(parsed[2].interval_ms == 500U &&
        strcmp(parsed[2].payload, "restart") == 0);

  /* v2 auto-selected when a script call is present. */
  MtRuleEntry v2[1] = {{.trigger = MT_RULE_TRIG_COLLIDE,
                        .effect = MT_RULE_ACT_CALL_SCRIPT,
                        .source_id = 1,
                        .target_id = 2}};
  copy_str((TestBuf){v2[0].payload, sizeof v2[0].payload}, "a.mt2#f(1)");
  CHECK(mt_rules_format_text(
            v2, 1U,
            (MtRuleFormatOpts){.force_v2 = false, .out_version = &version},
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(version == 2U && strncmp(buf, "mathot-rules-v2\nchecksum=", 25) == 0);
  CHECK(mt_rules_parse_text(buf, len,
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_SUCCESS);
  CHECK(count == 1U && pver == 2U &&
        parsed[0].effect == MT_RULE_ACT_CALL_SCRIPT);

  /* force_v2 on v1-only rules. */
  CHECK(mt_rules_format_text(
            rules, 3U,
            (MtRuleFormatOpts){.force_v2 = true, .out_version = &version},
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(version == 2U && strncmp(buf, "mathot-rules-v2\n", 16) == 0);

  /* Empty rule set. */
  CHECK(mt_rules_format_text(
            NULL, 0U,
            (MtRuleFormatOpts){.force_v2 = false, .out_version = &version},
            (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) ==
        MT_SUCCESS);
  CHECK(version == 1U);
  CHECK(mt_rules_parse_text(buf, len,
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_SUCCESS);
  CHECK(count == 0U && pver == 1U);

  /* Rejections. */
  char bad[512];
  const char *body = "rule|0|0|4|0|3.0000|0|\n";
  const uint64_t body_sum = mt_rules_checksum(body, strlen(body));
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v0", body_sum,
                  body);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v3", body_sum,
                  body);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v99", body_sum,
                  body);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v1",
                  body_sum + 1ULL, body);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  const char *no_nl = "rule|0|0|4|0|3.0000|0|";
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v1",
                  mt_rules_checksum(no_nl, strlen(no_nl)), no_nl);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);

  char nul[128];
  fill_bytes(nul, (TestFill){.val = 0U, .len = sizeof nul});
  const char *hdr_prefix = "mathot-rules-v1\nchecksum=";
  for (size_t i = 0U; hdr_prefix[i] != '\0'; ++i)
    nul[i] = hdr_prefix[i];
  CHECK(mt_rules_parse_text(nul, 64U,
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* v1 with effect 8 and v2 with traversal are rejected. */
  const char *eff8 = "rule|1|8|1|2|0.0000|0|a.mt2#f()\n";
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v1",
                  mt_rules_checksum(eff8, strlen(eff8)), eff8);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  const char *trav = "rule|1|8|1|2|0.0000|0|../evil.mt2#f()\n";
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v2",
                  mt_rules_checksum(trav, strlen(trav)), trav);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Caller buffer untouched on error. */
  MtRuleEntry guard[MT_RULES_MAX];
  fill_bytes(guard, (TestFill){.val = 0x5AU, .len = sizeof guard});
  const MtRuleEntry snapshot = guard[0];
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = guard,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(&snapshot, &guard[0], sizeof snapshot));

  /* Small output buffer. */
  char tiny[16];
  CHECK(
      mt_rules_format_text(
          rules, 3U,
          (MtRuleFormatOpts){.force_v2 = false, .out_version = &version},
          (MtRuleTextOut){.buf = tiny, .cap = sizeof tiny, .out_len = &len}) ==
      MT_ERROR_OUT_OF_MEMORY);
  CHECK(tiny[0] == '\0' && len == 0U);
}

static void check_export_and_execute(void) {
  MtRuleEntry mix[10] = {0};
  mix[0] = (MtRuleEntry){.trigger = MT_RULE_TRIG_INPUT,
                         .effect = MT_RULE_ACT_MOVE,
                         .source_id = 1,
                         .speed = 3.0f};
  mix[1] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_ADD_SCORE,
                         .source_id = 1,
                         .target_id = 2};
  mix[2] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_COLLECT,
                         .source_id = 1,
                         .target_id = 2};
  mix[3] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_PLAY_AUDIO,
                         .source_id = 1,
                         .target_id = 2};
  copy_str((TestBuf){mix[3].payload, sizeof mix[3].payload},
           "assets/tone2.wav");
  mix[4] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_SET_VAR,
                         .source_id = 1,
                         .target_id = 2};
  copy_str((TestBuf){mix[4].payload, sizeof mix[4].payload}, "keys+=1");
  mix[5] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_IF_VAR_SCENE,
                         .source_id = 1,
                         .target_id = 2};
  copy_str((TestBuf){mix[5].payload, sizeof mix[5].payload}, "keys>=1:restart");
  mix[6] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_FSM_TRIGGER,
                         .source_id = 1,
                         .target_id = 2};
  copy_str((TestBuf){mix[6].payload, sizeof mix[6].payload}, "GotKey");
  mix[7] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                         .effect = MT_RULE_ACT_CALL_SCRIPT,
                         .source_id = 1,
                         .target_id = 2};
  copy_str((TestBuf){mix[7].payload, sizeof mix[7].payload}, "a.mt2#f(1)");
  mix[8] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                         .effect = MT_RULE_ACT_SWITCH_SCENE,
                         .interval_ms = 500U};
  copy_str((TestBuf){mix[8].payload, sizeof mix[8].payload}, "restart");
  mix[9] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                         .effect = MT_RULE_ACT_ADD_SCORE,
                         .interval_ms = 250U};

  char code[32768];
  size_t code_len = 0U;
  CHECK(mt_rules_export_script2(mix, 10U, NULL,
                                (MtRuleTextOut){.buf = code,
                                                .cap = sizeof code,
                                                .out_len = &code_len}) ==
        MT_SUCCESS);
  CHECK(code_len > 0U && code[code_len] == '\0');
  CHECK(
      strstr(code, "// Generated from Mathot visual rules (mathot-rules-v2)") !=
      NULL);
  CHECK(strstr(code, "fn rules_step(dx: int, dy: int, dt_ms: int) -> int {") !=
        NULL);
  CHECK(strstr(code, "enum RuleVar { VAR_KEYS = 0 };") != NULL);
  CHECK(strstr(code, "enum RuleAudio { AUDIO_ASSETS_TONE2_WAV = 0 };") != NULL);
  CHECK(strstr(code, "enum RuleScene { SCENE_RESTART = 0 };") != NULL);
  CHECK(strstr(code, "enum RuleFsm { FSM_GOTKEY = 0 };") != NULL);

  MockRt rt = {0};
  for (int i = 0; i < 16; ++i) {
    rt.collide[i] = true;
    rt.timer[i] = true;
    rt.visible[i] = true;
  }
  int64_t result = 0;
  CHECK(run_rules(code, &rt, (StepIn){.dx = 1, .dy = 0, .dt_ms = 1000},
                  &result) == MT_SUCCESS);
  CHECK(result == 6);
  CHECK(rt.move_calls == 1 && rt.score == 10 && rt.collect_calls == 1);
  CHECK(rt.audio_plays == 1 && rt.vars[0] == 1 && rt.scene_switches == 1);
  CHECK(rt.fsm_triggers == 0 && rt.script_calls == 0);

  /* Only timers fire: rule 8 switches scene and returns early. */
  rt = (MockRt){0};
  rt.timer[8] = true;
  CHECK(run_rules(code, &rt, (StepIn){.dx = 0, .dy = 0, .dt_ms = 1000},
                  &result) == MT_SUCCESS);
  CHECK(result == 1 && rt.scene_switches == 1 && rt.score == 0);

  /* Only the timer score rule fires. */
  rt = (MockRt){0};
  rt.timer[9] = true;
  CHECK(run_rules(code, &rt, (StepIn){.dx = 0, .dy = 0, .dt_ms = 1000},
                  &result) == MT_SUCCESS);
  CHECK(result == 1 && rt.score == 10 && rt.scene_switches == 0);

  /* Empty rule set. */
  CHECK(mt_rules_export_script2(NULL, 0U, NULL,
                                (MtRuleTextOut){.buf = code,
                                                .cap = sizeof code,
                                                .out_len = &code_len}) ==
        MT_SUCCESS);
  CHECK(strstr(code, "  return 0;\n") != NULL);
  rt = (MockRt){0};
  CHECK(run_rules(code, &rt, (StepIn){.dx = 1, .dy = 1, .dt_ms = 16},
                  &result) == MT_SUCCESS);
  CHECK(result == 0 && rt.move_calls == 0);

  /* More than 16 symbols falls back to integer literals. */
  MtRuleEntry many[20] = {0};
  for (int i = 0; i < 20; ++i) {
    many[i] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                            .effect = MT_RULE_ACT_SET_VAR,
                            .source_id = 1,
                            .target_id = 2};
    make_var_assign((TestBuf){many[i].payload, sizeof many[i].payload}, i);
  }
  CHECK(mt_rules_export_script2(many, 20U, NULL,
                                (MtRuleTextOut){.buf = code,
                                                .cap = sizeof code,
                                                .out_len = &code_len}) ==
        MT_SUCCESS);
  CHECK(strstr(code, "enum RuleVar") == NULL);
  rt = (MockRt){0};
  for (int i = 0; i < 16; ++i)
    rt.collide[i] = true;
  CHECK(run_rules(code, &rt, (StepIn){.dx = 0, .dy = 0, .dt_ms = 16},
                  &result) == MT_SUCCESS);
  CHECK(result == 16 && rt.vars[0] == 1 && rt.vars[7] == 8);

  /* Small output buffer. */
  char tiny[16];
  CHECK(mt_rules_export_script2(mix, 10U, NULL,
                                (MtRuleTextOut){.buf = tiny,
                                                .cap = sizeof tiny,
                                                .out_len = &code_len}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(tiny[0] == '\0' && code_len == 0U);
  CHECK(
      mt_rules_export_script2(
          mix, 10U, NULL,
          (MtRuleTextOut){.buf = code, .cap = sizeof code, .out_len = NULL}) ==
      MT_SUCCESS);
}

static void check_host_specs(void) {
  CHECK(mt_rules_bridge_host_specs(NULL, 0U) ==
        (size_t)MT_RULES_BRIDGE_HOST_COUNT);
  MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
  CHECK(mt_rules_bridge_host_specs(hosts, MT_RULES_BRIDGE_HOST_COUNT) ==
        (size_t)MT_RULES_BRIDGE_HOST_COUNT);
  static const char *const kNames[MT_RULES_BRIDGE_HOST_COUNT] = {
      "rule_add_score",   "rule_get_score",     "rule_move",
      "rule_collect",     "rule_set_visible",   "rule_node_x",
      "rule_node_y",      "rule_set_pos",       "rule_var_get",
      "rule_var_set",     "rule_play_audio",    "rule_switch_scene",
      "rule_fsm_trigger", "rule_collide_enter", "rule_timer_tick",
      "rule_call_script"};
  for (size_t i = 0U; i < (size_t)MT_RULES_BRIDGE_HOST_COUNT; ++i) {
    CHECK(hosts[i].name != NULL && strcmp(hosts[i].name, kNames[i]) == 0);
    CHECK(hosts[i].fn == NULL);
    CHECK(hosts[i].param_types != NULL || hosts[i].arity == 0U);
  }
  CHECK(hosts[0].arity == 1U && hosts[0].return_type == MT_VM2_TYPE_INT);
  CHECK(hosts[1].arity == 0U && hosts[1].param_types == NULL);
  CHECK(hosts[2].arity == 4U && hosts[2].param_types[1] == MT_VM2_TYPE_FIXED);
  CHECK(hosts[13].return_type == MT_VM2_TYPE_BOOL);
  CHECK(hosts[14].return_type == MT_VM2_TYPE_BOOL);
  CHECK(hosts[10].required_caps == MT_VM2_CAP_AUDIO);
  CHECK(mt_rules_bridge_host_specs(hosts, 2U) ==
        (size_t)MT_RULES_BRIDGE_HOST_COUNT);
}

int main(void) {
  check_script_paths();
  check_script_call_roundtrip();
  check_rules_text_roundtrip();
  check_host_specs();
  check_export_and_execute();
  puts("EDITOR_RULES_OK paths=1 calls=1 text=1 hosts=16 export=1");
  return 0;
}
