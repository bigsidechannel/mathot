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
  build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v4", body_sum,
                  body);
  CHECK(mt_rules_parse_text(bad, strlen(bad),
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* v3 header with 8-field v2 body must be rejected. */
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

static void check_conditions_and_v3(void) {
  static const char *const kValidConds[] = {
      "always",
      "var:alive:bool==true",
      "var:alive#5:bool!=false",
      "var:keys:int>=1",
      "var:score#12:int<-42",
      "var:hp:float<=25.5",
      "var:vel#3:float>-1.25",
      "var:zero:float==0.0",
      "var:phase:str==boss_1",
      "var:tag#9:str!=",
  };
  for (size_t i = 0U; i < sizeof kValidConds / sizeof kValidConds[0]; ++i) {
    MtRuleCondition cond = {0};
    CHECK(mt_rules_parse_condition(kValidConds[i], &cond) == MT_SUCCESS);
    CHECK(mt_rules_condition_valid(&cond));
    char buf[MT_RULES_COND_TEXT_MAX];
    size_t len = 0U;
    CHECK(mt_rules_format_condition(&cond, (MtRuleTextOut){.buf = buf,
                                                           .cap = sizeof buf,
                                                           .out_len = &len}) ==
          MT_SUCCESS);
    CHECK(strcmp(buf, kValidConds[i]) == 0);
  }

  /* Negative condition cases must leave caller struct byte-for-byte untouched.
   */
  MtRuleCondition sentinel = {0};
  CHECK(mt_rules_parse_condition("var:keep#7:int==3", &sentinel) == MT_SUCCESS);
  const MtRuleCondition snap = sentinel;
  static const char *const kBadConds[] = {
      "",
      "never",
      "var::int==1",
      "var:1bad:int==1",
      "var:keys#0:int==1",
      "var:keys#abc:int==1",
      "var:keys:nope==1",
      "var:alive:bool<true",
      "var:alive:bool==1",
      "var:keys:int==9223372036854775808",
      "var:hp:float==nan",
      "var:hp:float==1.2.3",
      "var:tag:str>=abc",
      "var:tag:str==a|b",
      "var:tag:str==a\nb",
      "var:keys:int~1",
  };
  for (size_t i = 0U; i < sizeof kBadConds / sizeof kBadConds[0]; ++i) {
    CHECK(mt_rules_parse_condition(kBadConds[i], &sentinel) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(bytes_equal(&sentinel, &snap, sizeof sentinel));
  }
  CHECK(mt_rules_parse_condition(NULL, &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_rules_parse_condition("always", NULL) == MT_ERROR_INVALID_ARGUMENT);

  MtRuleCondition bad_float = {
      .kind = MT_RULE_COND_VAR,
      .op = MT_RULE_CMP_EQ,
      .value_type = MT_VAR_FLOAT,
      .float_value = NAN,
      .var_name = "hp",
  };
  CHECK(!mt_rules_condition_valid(&bad_float));
  char tiny[4];
  size_t len = 0U;
  CHECK(
      mt_rules_format_condition(
          &sentinel,
          (MtRuleTextOut){.buf = tiny, .cap = sizeof tiny, .out_len = &len}) ==
      MT_ERROR_OUT_OF_MEMORY);
  CHECK(tiny[0] == '\0' && len == 0U);

  /* Unified v3 round-trip, auto-versioning, and in-memory v1/v2 -> v3 upgrade.
   */
  MtRuleEntry v3[4] = {0};
  CHECK(
      mt_rules_build_preset(MT_RULE_PRESET_INPUT_MOVE,
                            (MtRulePresetSpec){.source_id = 1U, .speed = 4.5f},
                            &v3[0]) == MT_SUCCESS);
  CHECK(mt_rules_parse_condition("var:can_move:bool==true", &v3[0].condition) ==
        MT_SUCCESS);
  CHECK(mt_rules_build_preset(
            MT_RULE_PRESET_COLLIDE_IF_SCENE,
            (MtRulePresetSpec){.source_id = 1U, .target_id = 2U},
            &v3[1]) == MT_SUCCESS);
  v3[2] = (MtRuleEntry){.trigger = MT_RULE_TRIG_VAR_CHANGED,
                        .effect = MT_RULE_ACT_ADD_SCORE,
                        .source_id = 1U};
  CHECK(mt_rules_parse_condition("var:hp#2:float<=0.5", &v3[2].condition) ==
        MT_SUCCESS);
  CHECK(mt_rules_build_preset(
            MT_RULE_PRESET_COLLIDE_SCRIPT,
            (MtRulePresetSpec){.source_id = 1U,
                               .target_id = 2U,
                               .payload = "scripts/main.mt2#on_hit(10)"},
            &v3[3]) == MT_SUCCESS);
  CHECK(mt_rules_parse_condition("var:phase:str==ready", &v3[3].condition) ==
        MT_SUCCESS);

  char doc[16384];
  size_t doc_len = 0U;
  uint32_t ver = 0U;
  CHECK(mt_rules_format_text(v3, 4U, (MtRuleFormatOpts){.out_version = &ver},
                             (MtRuleTextOut){.buf = doc,
                                             .cap = sizeof doc,
                                             .out_len = &doc_len}) ==
        MT_SUCCESS);
  CHECK(ver == 3U && strncmp(doc, "mathot-rules-v3\nchecksum=", 25) == 0);

  MtRuleEntry parsed[MT_RULES_MAX];
  size_t count = 0U;
  uint32_t pver = 0U;
  CHECK(mt_rules_parse_text(doc, doc_len,
                            (MtRuleParseOut){.rules = parsed,
                                             .cap = MT_RULES_MAX,
                                             .out_count = &count,
                                             .out_version = &pver}) ==
        MT_SUCCESS);
  CHECK(pver == 3U && count == 4U);
  CHECK(parsed[0].condition.kind == MT_RULE_COND_VAR &&
        parsed[0].condition.value_type == MT_VAR_BOOL &&
        parsed[0].condition.int_value == 1);
  CHECK(parsed[1].effect == MT_RULE_ACT_SWITCH_SCENE &&
        parsed[1].condition.op == MT_RULE_CMP_GE &&
        parsed[1].condition.int_value == 1 &&
        strcmp(parsed[1].payload, "restart") == 0);
  CHECK(parsed[2].trigger == MT_RULE_TRIG_VAR_CHANGED &&
        parsed[2].condition.var_id == 2U &&
        fabsf(parsed[2].condition.float_value - 0.5f) < 1e-6f);
  CHECK(parsed[3].effect == MT_RULE_ACT_CALL_SCRIPT &&
        strcmp(parsed[3].condition.string_value, "ready") == 0);

  /* In-memory upgrade of legacy v1/v2 IF_VAR_SCENE into v3 COND_VAR + SCENE. */
  MtRuleEntry legacy[2] = {0};
  legacy[0] = (MtRuleEntry){.trigger = MT_RULE_TRIG_COLLIDE,
                            .effect = MT_RULE_ACT_IF_VAR_SCENE,
                            .source_id = 1U,
                            .target_id = 2U};
  copy_str((TestBuf){legacy[0].payload, sizeof legacy[0].payload},
           "keys>=2:scenes/next.mtscene");
  legacy[1] = (MtRuleEntry){.trigger = MT_RULE_TRIG_TIMER,
                            .effect = MT_RULE_ACT_ADD_SCORE,
                            .source_id = 1U,
                            .interval_ms = 250U};
  MtRuleEntry upgraded[4] = {0};
  size_t up_count = 0U;
  uint32_t up_ver = 0U;
  CHECK(mt_rules_upgrade_v3(legacy, 2U,
                            (MtRuleParseOut){.rules = upgraded,
                                             .cap = 4U,
                                             .out_count = &up_count,
                                             .out_version = &up_ver}) ==
        MT_SUCCESS);
  CHECK(up_ver == 3U && up_count == 2U);
  CHECK(upgraded[0].effect == MT_RULE_ACT_SWITCH_SCENE &&
        upgraded[0].condition.kind == MT_RULE_COND_VAR &&
        upgraded[0].condition.op == MT_RULE_CMP_GE &&
        upgraded[0].condition.int_value == 2 &&
        strcmp(upgraded[0].condition.var_name, "keys") == 0 &&
        strcmp(upgraded[0].payload, "scenes/next.mtscene") == 0);
  CHECK(upgraded[1].condition.kind == MT_RULE_COND_NONE &&
        upgraded[1].interval_ms == 250U);

  /* Negative v3 parse/format/capacity checks. */
  char bad[512];
  static const char *const kBadV3Bodies[] = {
      "rule|3|3|1|0|0.0000|0|always|\n",
      "rule|1|6|1|2|0.0000|0|var:keys:int>=1|keys>=1:restart\n",
      "rule|1|5|1|2|0.0000|0|always|bad_var_expr\n",
      "rule|1|1|1|2|0.0000|0|always|../evil.wav\n",
      "rule|1|2|1|2|0.0000|0|always|/abs/scene.mtscene\n",
      "rule|1|3|1|2|0.0000|0|var:alive:bool<true|\n",
      "rule|4|3|1|2|0.0000|0|always|\n",
  };
  for (size_t i = 0U; i < sizeof kBadV3Bodies / sizeof kBadV3Bodies[0]; ++i) {
    const char *b = kBadV3Bodies[i];
    build_rules_doc((TestBuf){bad, sizeof bad}, "mathot-rules-v3",
                    mt_rules_checksum(b, strlen(b)), b);
    CHECK(mt_rules_parse_text(bad, strlen(bad),
                              (MtRuleParseOut){.rules = parsed,
                                               .cap = MT_RULES_MAX,
                                               .out_count = &count,
                                               .out_version = &pver}) ==
          MT_ERROR_INVALID_ARGUMENT);
  }
  /* Capacity overflow rejected without mutating destination, count, or version.
   */
  MtRuleEntry small_cap[2];
  fill_bytes(small_cap, (TestFill){.val = 0x3CU, .len = sizeof small_cap});
  const MtRuleEntry cap_snap = small_cap[0];
  size_t keep_count = 7U;
  uint32_t keep_ver = 2U;
  CHECK(mt_rules_parse_text(doc, doc_len,
                            (MtRuleParseOut){.rules = small_cap,
                                             .cap = 2U,
                                             .out_count = &keep_count,
                                             .out_version = &keep_ver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(&small_cap[0], &cap_snap, sizeof cap_snap));
  CHECK(keep_count == 7U && keep_ver == 2U);

  /* Corrupt v1/v2 SET_VAR / IF_VAR_SCENE rejected atomically without mutating
   * output entries, count, or version. */
  static const char *const kBadLegacyDocs[3][2] = {
      {"mathot-rules-v1", "rule|1|5|1|2|0.0000|0|bad_assign\n"},
      {"mathot-rules-v1", "rule|1|6|1|2|0.0000|0|keys>=1:../evil.mtscene\n"},
      {"mathot-rules-v2", "rule|1|6|1|2|0.0000|0|not_a_condition\n"},
  };
  for (size_t i = 0U; i < 3U; ++i) {
    build_rules_doc(
        (TestBuf){bad, sizeof bad}, kBadLegacyDocs[i][0],
        mt_rules_checksum(kBadLegacyDocs[i][1], strlen(kBadLegacyDocs[i][1])),
        kBadLegacyDocs[i][1]);
    CHECK(mt_rules_parse_text(bad, strlen(bad),
                              (MtRuleParseOut){.rules = small_cap,
                                               .cap = 2U,
                                               .out_count = &keep_count,
                                               .out_version = &keep_ver}) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(bytes_equal(&small_cap[0], &cap_snap, sizeof cap_snap));
    CHECK(keep_count == 7U && keep_ver == 2U);
  }
  /* Failed mt_rules_upgrade_v3 leaves destination, count, and version intact.
   */
  MtRuleEntry bad_upgrade[2] = {legacy[0], legacy[1]};
  copy_str((TestBuf){bad_upgrade[0].payload, sizeof bad_upgrade[0].payload},
           "keys>=1:../escape.mtscene");
  CHECK(mt_rules_upgrade_v3(bad_upgrade, 2U,
                            (MtRuleParseOut){.rules = small_cap,
                                             .cap = 2U,
                                             .out_count = &keep_count,
                                             .out_version = &keep_ver}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(&small_cap[0], &cap_snap, sizeof cap_snap));
  CHECK(keep_count == 7U && keep_ver == 2U);

  /* Export v3 rules to Script 2.0, compile and run on MtVm2. */
  char code[32768];
  size_t code_len = 0U;
  CHECK(mt_rules_export_script2(v3, 4U, NULL,
                                (MtRuleTextOut){.buf = code,
                                                .cap = sizeof code,
                                                .out_len = &code_len}) ==
        MT_SUCCESS);
  CHECK(
      strstr(code, "// Generated from Mathot visual rules (mathot-rules-v3)") !=
      NULL);
  MockRt rt = {0};
  rt.collide[1] = true;
  rt.collide[3] = true;
  rt.vars[0] = 1;      /* can_move == true */
  rt.vars[1] = 0;      /* keys < 1 (rule 2 does not switch scene yet) */
  rt.vars[2] = 250000; /* hp = 0.25 <= 0.5 -> triggers rule 3 (+10 score) */
  rt.vars[3] = 0;      /* phase != ready */
  int64_t fired = 0;
  CHECK(run_rules(code, &rt, (StepIn){.dx = 1, .dy = 0, .dt_ms = 16}, &fired) ==
        MT_SUCCESS);
  CHECK(fired == 2 && rt.move_calls == 1 && rt.score == 10 &&
        rt.scene_switches == 0 && rt.script_calls == 0);
}

static void check_vars_events_and_presets(void) {
  /* Preset builder + MtBehaviorRule round-trip. */
  MtRuleEntry timer_score = {0};
  CHECK(mt_rules_build_preset(
            MT_RULE_PRESET_TIMER_SCORE,
            (MtRulePresetSpec){.source_id = 7U, .interval_ms = 250U},
            &timer_score) == MT_SUCCESS);
  MtBehaviorRule beh = {0};
  CHECK(mt_rules_to_behavior(&timer_score, &beh) == MT_SUCCESS);
  CHECK(beh.trigger == MT_TRIGGER_TIMER &&
        beh.interval_ns == UINT64_C(250000000) &&
        beh.effect == MT_EFFECT_ADD_SCORE && beh.target_node == 7U &&
        beh.score_delta == 10);
  MtRuleEntry round = {0};
  CHECK(mt_rules_from_behavior(&beh, &round) == MT_SUCCESS);
  CHECK(round.trigger == MT_RULE_TRIG_TIMER &&
        round.effect == MT_RULE_ACT_ADD_SCORE && round.interval_ms == 250U &&
        round.source_id == 7U);

  /* Conditioned rule cannot be losslessly lowered to legacy MtBehaviorRule. */
  MtRuleEntry cond_rule = {0};
  CHECK(mt_rules_build_preset(
            MT_RULE_PRESET_COLLIDE_IF_SCENE,
            (MtRulePresetSpec){.source_id = 1U, .target_id = 2U},
            &cond_rule) == MT_SUCCESS);
  const MtBehaviorRule beh_snap = beh;
  CHECK(mt_rules_to_behavior(&cond_rule, &beh) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(&beh, &beh_snap, sizeof beh));

  /* Negative preset call leaves out untouched. */
  const MtRuleEntry rule_snap = cond_rule;
  CHECK(mt_rules_build_preset(MT_RULE_PRESET_COLLIDE_AUDIO,
                              (MtRulePresetSpec){.source_id = 1U,
                                                 .target_id = 2U,
                                                 .payload = "../bad.wav"},
                              &cond_rule) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(bytes_equal(&cond_rule, &rule_snap, sizeof cond_rule));

  /* MtVarStore integration: stable var_id survives rename, scope fallback
   * works. */
  MtVarStore store;
  mt_var_store_init(&store);
  uint64_t keys_id = 0U;
  uint64_t hp_id = 0U;
  uint64_t phase_id = 0U;
  uint64_t alive_id = 0U;
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                   .type = MT_VAR_INT64,
                                   .name = "keys",
                                   .initial_value = mt_var_value_int64(3)},
                      &keys_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                   .owner_node_id = 4U,
                                   .type = MT_VAR_FLOAT,
                                   .name = "hp",
                                   .initial_value = mt_var_value_float(12.5f)},
                      &hp_id) == MT_SUCCESS);
  MtVarValue str_val = {0};
  CHECK(mt_var_value_string("boss", &str_val) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_STRING,
                                   .name = "phase",
                                   .initial_value = str_val},
                      &phase_id) == MT_SUCCESS);
  CHECK(mt_var_define(&store,
                      &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                   .type = MT_VAR_BOOL,
                                   .name = "alive",
                                   .initial_value = mt_var_value_bool(true)},
                      &alive_id) == MT_SUCCESS);
  CHECK(mt_var_rename(&store, keys_id, "gold_keys") == MT_SUCCESS);

  MtRuleCondition c_id = {0};
  CHECK(mt_rules_parse_condition("var:keys#1:int>=3", &c_id) == MT_SUCCESS);
  c_id.var_id = keys_id;
  bool matched = false;
  CHECK(mt_rules_eval_condition(&c_id, &store, 0U, &matched) == MT_SUCCESS &&
        matched);

  MtRuleCondition c_hp = {0};
  CHECK(mt_rules_parse_condition("var:hp:float<15.0", &c_hp) == MT_SUCCESS);
  CHECK(mt_rules_eval_condition(&c_hp, &store, 4U, &matched) == MT_SUCCESS &&
        matched);
  /* Missing in wrong node scope -> error, matched untouched. */
  matched = true;
  CHECK(mt_rules_eval_condition(&c_hp, &store, 99U, &matched) ==
            MT_ERROR_INVALID_ARGUMENT &&
        matched);

  /* Type mismatch rejected without mutating matched. */
  MtRuleCondition c_badtype = {0};
  CHECK(mt_rules_parse_condition("var:alive:int==1", &c_badtype) == MT_SUCCESS);
  matched = false;
  CHECK(mt_rules_eval_condition(&c_badtype, &store, 0U, &matched) ==
            MT_ERROR_INVALID_ARGUMENT &&
        !matched);

  MtRuleCondition c_str = {0};
  CHECK(mt_rules_parse_condition("var:phase:str==boss", &c_str) == MT_SUCCESS);
  CHECK(mt_rules_eval_condition(&c_str, &store, 0U, &matched) == MT_SUCCESS &&
        matched);

  /* MtEventQueue integration: event source mapping and record matching. */
  MtEventSource ev_src = MT_EVENT_SRC_INPUT;
  CHECK(mt_rules_trigger_event_source(MT_RULE_TRIG_INPUT, &ev_src) &&
        ev_src == MT_EVENT_SRC_INPUT);
  CHECK(mt_rules_trigger_event_source(MT_RULE_TRIG_COLLIDE, &ev_src) &&
        ev_src == MT_EVENT_SRC_CONTACT);
  CHECK(mt_rules_trigger_event_source(MT_RULE_TRIG_TIMER, &ev_src) &&
        ev_src == MT_EVENT_SRC_TIMER);
  CHECK(mt_rules_trigger_event_source(MT_RULE_TRIG_VAR_CHANGED, &ev_src) &&
        ev_src == MT_EVENT_SRC_VAR_CHANGED);
  CHECK(!mt_rules_trigger_event_source(99, &ev_src));

  MtEventQueue q;
  CHECK(mt_event_queue_init(&q, mt_event_queue_config_default()) == MT_SUCCESS);
  bool changed = false;
  CHECK(
      mt_event_queue_var_set(
          &q, &store,
          &(MtEventVarWrite){.var_id = keys_id, .value = mt_var_value_int64(5)},
          &changed) == MT_SUCCESS &&
      changed);
  const MtEventRecord *ev = mt_event_queue_pending_at(&q, 0U);
  CHECK(ev != NULL);
  MtRuleEntry var_rule = {.trigger = MT_RULE_TRIG_VAR_CHANGED,
                          .effect = MT_RULE_ACT_ADD_SCORE,
                          .condition = c_id};
  CHECK(mt_rules_match_event(&var_rule, ev, &matched) == MT_SUCCESS && matched);
  CHECK(mt_rules_match_event(&timer_score, ev, &matched) == MT_SUCCESS &&
        !matched);
  CHECK(mt_rules_match_event(&cond_rule,
                             &(MtEventRecord){.source = MT_EVENT_SRC_CONTACT,
                                              .event_type = 1U,
                                              .sender_id = 1U,
                                              .target_id = 2U},
                             &matched) == MT_SUCCESS &&
        matched);
}

static int run_parity_cli(int argc, char **argv) {
  const char *mode = argv[1];
  const char *rules_path = argv[2];
  FILE *fp = fopen(rules_path, "rb");
  if (!fp)
    return 1;
  char raw[32769];
  const size_t n = fread(raw, 1U, sizeof raw - 1U, fp);
  const bool ok_read = feof(fp) && !ferror(fp);
  if (fclose(fp) != 0 || !ok_read)
    return 1;
  raw[n] = '\0';

  MtRuleEntry rules[MT_RULES_MAX];
  size_t count = 0U;
  uint32_t ver = 0U;
  if (mt_rules_parse_text(raw, n,
                          (MtRuleParseOut){.rules = rules,
                                           .cap = MT_RULES_MAX,
                                           .out_count = &count,
                                           .out_version = &ver}) != MT_SUCCESS)
    return 1;

  if (strcmp(mode, "--parity-roundtrip") == 0) {
    const bool upgrade = argc >= 4 && strcmp(argv[3], "v3") == 0;
    MtRuleEntry out_rules[MT_RULES_MAX];
    const MtRuleEntry *src_rules = rules;
    size_t src_count = count;
    if (upgrade) {
      if (mt_rules_upgrade_v3(rules, count,
                              (MtRuleParseOut){.rules = out_rules,
                                               .cap = MT_RULES_MAX,
                                               .out_count = &src_count}) !=
          MT_SUCCESS)
        return 1;
      src_rules = out_rules;
    }
    char out[32768];
    size_t out_len = 0U;
    if (mt_rules_format_text(
            src_rules, src_count,
            (MtRuleFormatOpts){.force_v2 = (!upgrade && ver == 2U),
                               .force_v3 = (upgrade || ver == 3U)},
            (MtRuleTextOut){.buf = out,
                            .cap = sizeof out,
                            .out_len = &out_len}) != MT_SUCCESS)
      return 1;
    return fwrite(out, 1U, out_len, stdout) == out_len ? 0 : 1;
  }

  if (strcmp(mode, "--parity-to-script") == 0) {
    MtEditorScene scene = {0};
    mt_editor_scene_init(&scene);
    const MtEditorScene *scene_ptr = NULL;
    if (argc >= 4 && argv[3][0] != '\0') {
      if (mt_editor_scene_load(argv[3], &scene) != MT_SUCCESS) {
        mt_editor_scene_free(&scene);
        return 1;
      }
      scene_ptr = &scene;
    }
    char code[32768];
    size_t code_len = 0U;
    const MtResult res = mt_rules_export_script2(
        rules, count, scene_ptr,
        (MtRuleTextOut){.buf = code, .cap = sizeof code, .out_len = &code_len});
    mt_editor_scene_free(&scene);
    if (res != MT_SUCCESS)
      return 1;
    return fwrite(code, 1U, code_len, stdout) == code_len ? 0 : 1;
  }
  return 2;
}

int main(int argc, char **argv) {
  if (argc >= 3 && (strcmp(argv[1], "--parity-roundtrip") == 0 ||
                    strcmp(argv[1], "--parity-to-script") == 0))
    return run_parity_cli(argc, argv);
  check_script_paths();
  check_script_call_roundtrip();
  check_rules_text_roundtrip();
  check_conditions_and_v3();
  check_vars_events_and_presets();
  check_host_specs();
  check_export_and_execute();
  puts("EDITOR_RULES_OK paths=1 calls=1 text=1 v3=1 vars_events=1 hosts=16 "
       "export=1");
  return 0;
}
