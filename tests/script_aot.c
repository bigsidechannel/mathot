#include "script2_aot.h"
#include <stdio.h>

extern const MtScriptAot mt_aot_script_parity;
extern const MtScriptAot mt_aot_script_host;

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      puts(#x);                                                                \
      return 1;                                                                \
    }                                                                          \
  } while (0)
#define SAME(x, y)                                                             \
  do {                                                                         \
    const MtResult interpreted = (x);                                          \
    const MtResult native = (y);                                               \
    CHECK(interpreted == native);                                              \
    CHECK(mt_vm2_state_hash(&ref) == mt_vm2_state_hash(&gen));                 \
    CHECK(ref.pc == gen.pc && ref.fault == gen.fault &&                        \
          ref.status == gen.status && ref.total_steps == gen.total_steps);     \
  } while (0)

static MtResult score(void *user, const int64_t *args, size_t n, int64_t *out) {
  (void)user;
  if (n != 1U)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = args[0];
  return MT_SUCCESS;
}

static int check_directory(const char *path) {
  char data[256];
  FILE *fp = fopen(path, "rb");
  CHECK(fp);
  size_t n = fread(data, 1, sizeof(data), fp);
  CHECK(n > 0 && n < sizeof(data) && !ferror(fp));
  CHECK(fclose(fp) == 0);
  CHECK(mt_game_aot_find(data, n));
  CHECK(!mt_game_aot_find(data, n - 1));
  data[0] = '!';
  CHECK(!mt_game_aot_find(data, n));
  return 0;
}

int main(void) {
  CHECK(check_directory("game/award.mt2") == 0);
  CHECK(check_directory("game/sub/double.mtscript") == 0);
  CHECK(!mt_game_aot_find(NULL, 0));
  CHECK(!mt_aot_script_parity.source);
  const MtScriptAot *a = &mt_aot_script_parity;
  static MtVm2Program source;
  static char text[4096];
  FILE *file = fopen("parity.mt2", "rb");
  CHECK(file);
  const size_t n = fread(text, 1, sizeof(text), file);
  CHECK(n > 0 && n < sizeof(text) && !ferror(file));
  CHECK(fclose(file) == 0);
  MtScript2Error error = {0};
  CHECK(mt_script2_compile(text, NULL, 0, &source, &error) == MT_SUCCESS);
  CHECK(source.program_hash == a->program->program_hash);
  for (size_t i = 0; i < source.length; ++i) {
    CHECK(source.code[i] == a->program->code[i]);
    CHECK(source.code_lines[i] == a->program->code_lines[i]);
  }
  MtVm2State ref = {0}, gen = {0};
  MtVm2Sandbox sb = mt_vm2_sandbox_default();
  SAME(mt_vm2_init(&ref, &source, sb), mt_vm2_init(&gen, a->program, sb));
  SAME(mt_vm2_resume(&ref, &source, NULL), mt_aot_resume(a, &gen, NULL));
  CHECK(gen.status == MT_VM2_STATUS_YIELDED && gen.yield_value == 24);
  uint8_t snapshot[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t len = 0;
  CHECK(mt_vm2_snapshot_save(&ref, snapshot, sizeof(snapshot), &len) ==
        MT_SUCCESS);
  CHECK(mt_vm2_snapshot_load(&gen, a->program, snapshot, len) == MT_SUCCESS);
  const MtVm2TickInput ticks[] = {{0, 0}, {1, 0}, {1, 0}, {0, 250000000}};
  for (size_t i = 0; i < 4; ++i) {
    SAME(mt_vm2_tick(&ref, &source, NULL, ticks[i]),
         mt_aot_tick(a, &gen, NULL, ticks[i]));
  }
  CHECK(gen.status == MT_VM2_STATUS_WAIT_EVENT);
  const MtVm2Event events[] = {{"other", 1}, {"bonus", 4}};
  for (size_t i = 0; i < 2; ++i) {
    bool one = false, two = false;
    SAME(mt_vm2_signal(&ref, &source, NULL, events[i], &one),
         mt_aot_signal(a, &gen, NULL, events[i], &two));
    CHECK(one == two && two == (i == 1));
  }
  CHECK(gen.status == MT_VM2_STATUS_FINISHED && gen.result == 42);
  for (int64_t arg = 0; arg < 3; ++arg) {
    MtVm2CallSpec call = {.name = "divide", .arg_count = 1, .args = &arg};
    SAME(mt_vm2_call(&ref, &source, NULL, sb, call),
         mt_aot_call(a, &gen, NULL, sb, call));
    if (arg == 0) {
      CHECK(gen.fault == MT_VM2_FAULT_ARITHMETIC);
    } else {
      CHECK(gen.result == 12 / arg);
    }
  }
  sb.max_steps_per_resume = 7;
  SAME(mt_vm2_init(&ref, &source, sb), mt_vm2_init(&gen, a->program, sb));
  SAME(mt_vm2_resume(&ref, &source, NULL), mt_aot_resume(a, &gen, NULL));
  CHECK(gen.fault == MT_VM2_FAULT_STEP_BUDGET && gen.total_steps == 7);
  a = &mt_aot_script_host;
  const MtVm2Type type = MT_VM2_TYPE_INT;
  const MtVm2HostBinding binding = {.name = "rule_add_score",
                                    .fn = score,
                                    .arity = 1,
                                    .required_caps = MT_VM2_CAP_WORLD_WRITE,
                                    .return_type = type,
                                    .param_types = &type};
  const MtVm2Context ctx = {.hosts = &binding, .host_count = 1};
  for (unsigned i = 0; i < 2; ++i) {
    sb = mt_vm2_sandbox_default();
    sb.allowed_caps = i ? MT_VM2_CAP_WORLD_WRITE : 0U;
    SAME(mt_vm2_init(&ref, a->program, sb), mt_vm2_init(&gen, a->program, sb));
    SAME(mt_vm2_resume(&ref, a->program, &ctx), mt_aot_resume(a, &gen, &ctx));
    if (i) {
      CHECK(gen.result == 17 && gen.total_host_calls == 1);
    } else {
      CHECK(gen.fault == MT_VM2_FAULT_CAPABILITY_DENIED);
    }
  }
  puts("SCRIPT_AOT_PARITY_OK");
  return 0;
}
