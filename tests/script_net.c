#include <float.h>
#include <limits.h>
#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void check_vm_and_hotreload(void) {
  /* 1'den 5'e kadar toplam = 15 hesaplayan döngülü baytkod programı. */
  const MtVmInstr sum5[] = {
      {MT_VM_PUSH, 0},
      {MT_VM_STORE, 0}, /* var[0] = sum = 0 */
      {MT_VM_PUSH, 1},
      {MT_VM_STORE, 1}, /* var[1] = i = 1 */
      /* loop (pc=4): if !(i < 6) goto 17 */
      {MT_VM_LOAD, 1},
      {MT_VM_PUSH, 6},
      {MT_VM_LT, 0},
      {MT_VM_JZ, 17},
      /* sum += i */
      {MT_VM_LOAD, 0},
      {MT_VM_LOAD, 1},
      {MT_VM_ADD, 0},
      {MT_VM_STORE, 0},
      /* i += 1 */
      {MT_VM_LOAD, 1},
      {MT_VM_PUSH, 1},
      {MT_VM_ADD, 0},
      {MT_VM_STORE, 1},
      {MT_VM_JMP, 4},
      /* done (pc=17) */
      {MT_VM_LOAD, 0},
      {MT_VM_HALT, 0},
  };
  MtVmResult res = {0};
  CHECK(mt_vm_run((MtVmProgram){.code = sum5, .length = 19, .max_steps = 200},
                  &res) == MT_SUCCESS);
  CHECK(res.top == 15 && res.vars[0] == 15);

  /* Adım sınırı sonsuz döngüyü güvenli biçimde reddetmeli. */
  const MtVmInstr inf[] = {{MT_VM_JMP, 0}};
  CHECK(mt_vm_run((MtVmProgram){.code = inf, .length = 1, .max_steps = 10},
                  &res) == MT_ERROR_INVALID_ARGUMENT);

  /* Canlı yenileme içerik özeti kontrolü */
  const char *path = "mathot_hotreload_test.txt";
  FILE *fp = fopen(path, "wb");
  CHECK(fp != NULL && fputs("v1", fp) != EOF && fclose(fp) == 0);
  MtFileStamp stamp = {0};
  bool changed = false;
  CHECK(mt_hotreload_check(path, &stamp, &changed) == MT_SUCCESS && changed);
  CHECK(mt_hotreload_check(path, &stamp, &changed) == MT_SUCCESS && !changed);

  fp = fopen(path, "wb");
  CHECK(fp != NULL && fputs("v2", fp) != EOF && fclose(fp) == 0);
  CHECK(mt_hotreload_check(path, &stamp, &changed) == MT_SUCCESS && changed);
  (void)remove(path);
}

static void check_replay_and_netsim(void) {
  const char *rpath = "mathot_replay_test.bin";
  MtReplayLog log = {0};
  mt_replay_init(&log, 4242ULL);
  CHECK(mt_replay_push(&log, (MtKeyEvent){1000, 44, true}) == MT_SUCCESS);
  CHECK(mt_replay_push(&log, (MtKeyEvent){5000, 44, false}) == MT_SUCCESS);
  CHECK(mt_replay_save(&log, rpath) == MT_SUCCESS);

  MtReplayLog loaded = {0};
  CHECK(mt_replay_load(rpath, &loaded) == MT_SUCCESS);
  CHECK(loaded.seed == 4242ULL && loaded.count == 2 &&
        loaded.events[0].key == 44 && loaded.events[1].time_ns == 5000);
  mt_replay_free(&log);
  mt_replay_free(&loaded);
  (void)remove(rpath);

  /* Ağ simülatörü: 50 ms gecikme, her 2. paket düşer. */
  MtNetSim *sim = NULL;
  CHECK(mt_netsim_create(
            (MtNetSimConfig){.latency_ns = 50000000ULL, .drop_every = 2},
            &sim) == MT_SUCCESS);
  CHECK(mt_netsim_send(sim, 10000000ULL,
                       (MtNetSnapshot){.tick = 1, .position = {0, 0}}) ==
        MT_SUCCESS);
  CHECK(mt_netsim_send(sim, 20000000ULL,
                       (MtNetSnapshot){.tick = 2, .position = {5, 0}}) ==
        MT_SUCCESS);
  CHECK(mt_netsim_send(sim, 30000000ULL,
                       (MtNetSnapshot){.tick = 3, .position = {10, 0}}) ==
        MT_SUCCESS);

  MtNetSnapshot a = {0};
  MtNetSnapshot b = {0};
  CHECK(!mt_netsim_recv(sim, 50000000ULL, &a));
  CHECK(mt_netsim_recv(sim, 60000000ULL, &a) && a.tick == 1);
  CHECK(mt_netsim_recv(sim, 80000000ULL, &b) && b.tick == 3);

  MtVec2 mid = {0};
  CHECK(mt_net_interpolate(a, b, 0.5f, &mid) == MT_SUCCESS);
  CHECK(fabsf(mid.x - 5.0f) < 1e-4f);

  /* D9.8: FLT_MAX ara degerleme tasmasi, zaman damgasi tasmasi, NaN anlik
     goruntu ve bozuk replay bellek/dosya korumasi. */
  const MtNetSnapshot max_snap = {
      .tick = 10, .position = {FLT_MAX, -FLT_MAX}, .velocity = {0.0f, 0.0f}};
  MtVec2 max_interp = {0};
  CHECK(mt_net_interpolate(max_snap, max_snap, 0.3f, &max_interp) ==
        MT_SUCCESS);
  CHECK(max_interp.x == FLT_MAX && max_interp.y == -FLT_MAX);

  CHECK(mt_netsim_send(sim, UINT64_MAX - 10ULL, a) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtNetSnapshot nan_snap = {
      .tick = 11, .position = {NAN, 0.0f}, .velocity = {0.0f, 0.0f}};
  CHECK(mt_netsim_send(sim, 40000000ULL, nan_snap) ==
        MT_ERROR_INVALID_ARGUMENT);
  mt_netsim_destroy(sim);

  MtReplayLog corrupt_log = {
      .seed = 1ULL, .events = NULL, .count = 2U, .capacity = 2U};
  CHECK(mt_replay_hash(&corrupt_log) == 0ULL);
  CHECK(mt_replay_push(&corrupt_log, (MtKeyEvent){100ULL, 1U, true}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_save(&corrupt_log, rpath) == MT_ERROR_INVALID_ARGUMENT);
}

typedef struct {
  MtBody2 body;
  MtRng rng;
  uint32_t collected_mask;
  int64_t score;
  bool grounded;
} ReplaySimState;

static void replay_sim_init(ReplaySimState *st, uint64_t seed) {
  *st = (ReplaySimState){
      .body = {.position = {-2.5f, 0.5f},
               .velocity = {0.0f, 0.0f},
               .acceleration = {0.0f, -12.0f},
               .half_extents = {0.4f, 0.5f}},
      .grounded = true,
  };
  mt_rng_seed(&st->rng, (MtRngSeed){.initstate = seed, .initseq = 17ULL});
}

static uint64_t replay_fnv_step(uint64_t hash, const void *data, size_t len) {
  const unsigned char *bytes = (const unsigned char *)data;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)bytes[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static uint64_t replay_sim_hash(const ReplaySimState *st) {
  uint64_t h = 14695981039346656037ULL;
  h = replay_fnv_step(h, &st->body.position.x, sizeof(float));
  h = replay_fnv_step(h, &st->body.position.y, sizeof(float));
  h = replay_fnv_step(h, &st->body.velocity.x, sizeof(float));
  h = replay_fnv_step(h, &st->body.velocity.y, sizeof(float));
  h = replay_fnv_step(h, &st->collected_mask, sizeof(st->collected_mask));
  h = replay_fnv_step(h, &st->score, sizeof(st->score));
  h = replay_fnv_step(h, &st->rng.state, sizeof(st->rng.state));
  return h;
}

static void replay_sim_apply_step(ReplaySimState *st, const MtStep *step,
                                  uint64_t step_ns) {
  static const MtAabb2 kGround = {{-20.0f, -1.0f}, {20.0f, 0.0f}};
  static const MtAabb2 kCoins[3] = {
      {{-1.2f, 0.1f}, {-0.6f, 0.9f}},
      {{0.4f, 0.9f}, {1.0f, 1.7f}},
      {{1.8f, 0.1f}, {2.4f, 0.9f}},
  };
  /* Eylemler: 0=Sol, 1=Sağ, 2=Zıpla, 3=Atıl. */
  const float dir = (step->actions[1].held ? 1.0f : 0.0f) -
                    (step->actions[0].held ? 1.0f : 0.0f);
  float speed = 4.0f;
  if (step->actions[3].held)
    speed = 7.0f;
  st->body.velocity.x = dir * speed;
  if (step->actions[2].presses > 0U && st->grounded) {
    st->body.velocity.y = 6.2f;
    st->grounded = false;
  }
  bool collided = false;
  CHECK(mt_body2_step(&st->body, step_ns, &kGround, 1U, &collided) ==
        MT_SUCCESS);
  st->grounded = collided && st->body.velocity.y == 0.0f;
  const MtAabb2 player_box = {
      {st->body.position.x - st->body.half_extents.x,
       st->body.position.y - st->body.half_extents.y},
      {st->body.position.x + st->body.half_extents.x,
       st->body.position.y + st->body.half_extents.y},
  };
  for (uint32_t i = 0; i < 3U; ++i) {
    const uint32_t bit = 1U << i;
    if ((st->collected_mask & bit) != 0U)
      continue;
    MtHit2 hit = {0};
    CHECK(mt_collide_aabb2(player_box, kCoins[i], &hit) == MT_SUCCESS);
    if (hit.hit) {
      st->collected_mask |= bit;
      st->score += 10 + (int64_t)mt_rng_range_i32(
                            &st->rng, (MtRangeI32){.min = 1, .max = 5});
    }
  }
}

typedef struct {
  int tick;
  uint32_t key;
  bool down;
} ScriptedKey;

static void check_c23_game_replay_determinism(void) {
  enum { TICKS = 120 };
  const uint64_t step_ns = 16666667ULL;
  const uint64_t seed = 0xC23D833ULL;
  const char *rpath = "mathot_c23_replay.mtrply";
  const char *bad_path = "mathot_c23_replay_bad.mtrply";
  (void)remove(rpath);
  (void)remove(bad_path);

  static const ScriptedKey kScript[] = {
      {0, 2U, true},                                     /* Sağ */
      {18, 3U, true},                                    /* Zıpla */
      {22, 3U, false}, {24, 4U, true},                   /* Atıl */
      {50, 4U, false}, {72, 2U, false},  {74, 1U, true}, /* Sol */
      {80, 3U, true},                                    /* Zıpla */
      {85, 3U, false}, {110, 1U, false},
  };

  /* 1. Canlı 60 Hz koşu ve kayıt. */
  MtInput *live_in = NULL;
  CHECK(mt_input_create(step_ns, &live_in) == MT_SUCCESS);
  for (uint32_t k = 1U; k <= 4U; ++k)
    CHECK(mt_input_bind(live_in, k, k - 1U) == MT_SUCCESS);
  MtReplayLog log = {0};
  mt_replay_init(&log, seed);
  ReplaySimState live_sim = {0};
  replay_sim_init(&live_sim, seed);
  size_t script_i = 0U;
  for (int t = 0; t < TICKS; ++t) {
    const uint64_t now_ns = (uint64_t)(t + 1) * step_ns;
    while (script_i < sizeof(kScript) / sizeof(kScript[0]) &&
           kScript[script_i].tick == t) {
      const MtKeyEvent ev = {.time_ns = now_ns,
                             .key = kScript[script_i].key,
                             .down = kScript[script_i].down};
      CHECK(mt_input_push(live_in, ev) == MT_SUCCESS);
      CHECK(mt_replay_push(&log, ev) == MT_SUCCESS);
      ++script_i;
    }
    MtStep st = {0};
    CHECK(mt_input_step(live_in, now_ns, &st));
    replay_sim_apply_step(&live_sim, &st, step_ns);
  }
  const uint64_t live_hash = replay_sim_hash(&live_sim);
  const uint64_t live_replay_hash = mt_replay_hash(&log);
  const uint32_t live_rng_next = mt_rng_u32(&live_sim.rng);
  CHECK(live_sim.score > 20 && live_sim.collected_mask != 0U);
  CHECK(mt_replay_save(&log, rpath) == MT_SUCCESS);
  mt_input_destroy(live_in);

  /* 2. Diskten yükle ve 60 Hz yeniden oynat. */
  MtReplayLog loaded = {0};
  CHECK(mt_replay_load(rpath, &loaded) == MT_SUCCESS);
  CHECK(mt_replay_hash(&loaded) == live_replay_hash);
  MtInput *rep_in = NULL;
  CHECK(mt_input_create(step_ns, &rep_in) == MT_SUCCESS);
  for (uint32_t k = 1U; k <= 4U; ++k)
    CHECK(mt_input_bind(rep_in, k, k - 1U) == MT_SUCCESS);
  MtReplayPlayer player = {0};
  CHECK(mt_replay_player_init(&player, &loaded) == MT_SUCCESS);
  ReplaySimState rep_sim = {0};
  replay_sim_init(&rep_sim, loaded.seed);
  for (int t = 0; t < TICKS; ++t) {
    const uint64_t now_ns = (uint64_t)(t + 1) * step_ns;
    size_t pushed = 0U;
    CHECK(mt_replay_player_feed(&player, rep_in, now_ns, &pushed) ==
          MT_SUCCESS);
    MtStep st = {0};
    CHECK(mt_input_step(rep_in, now_ns, &st));
    replay_sim_apply_step(&rep_sim, &st, step_ns);
  }
  CHECK(mt_replay_player_done(&player));
  CHECK(replay_sim_hash(&rep_sim) == live_hash &&
        rep_sim.score == live_sim.score &&
        rep_sim.collected_mask == live_sim.collected_mask &&
        mt_rng_u32(&rep_sim.rng) == live_rng_next);
  mt_input_destroy(rep_in);

  /* 3. Düzensiz kare aralıkları (MtStepper2 ile aynı toplam süre). */
  const uint64_t total_ns = (uint64_t)TICKS * step_ns;
  static const uint64_t kFrameDeltas[] = {33333334ULL, 8333333ULL, 25000000ULL,
                                          16666667ULL};
  MtStepper2 stepper = {0};
  CHECK(mt_stepper2_init(step_ns, &stepper) == MT_SUCCESS);
  MtInput *var_in = NULL;
  CHECK(mt_input_create(step_ns, &var_in) == MT_SUCCESS);
  for (uint32_t k = 1U; k <= 4U; ++k)
    CHECK(mt_input_bind(var_in, k, k - 1U) == MT_SUCCESS);
  MtReplayPlayer var_player = {0};
  CHECK(mt_replay_player_init(&var_player, &loaded) == MT_SUCCESS);
  ReplaySimState var_sim = {0};
  replay_sim_init(&var_sim, loaded.seed);
  uint64_t elapsed_ns = 0ULL;
  size_t frame_idx = 0U;
  while (elapsed_ns < total_ns) {
    uint64_t dt = kFrameDeltas[frame_idx++ % 4U];
    if (elapsed_ns + dt > total_ns)
      dt = total_ns - elapsed_ns;
    elapsed_ns += dt;
    stepper.accumulator_ns += dt;
    while (stepper.accumulator_ns >= stepper.fixed_step_ns) {
      stepper.accumulator_ns -= stepper.fixed_step_ns;
      stepper.step_count++;
      const uint64_t sim_ns = stepper.step_count * step_ns;
      CHECK(mt_replay_player_feed(&var_player, var_in, sim_ns, NULL) ==
            MT_SUCCESS);
      MtStep st = {0};
      CHECK(mt_input_step(var_in, sim_ns, &st));
      replay_sim_apply_step(&var_sim, &st, step_ns);
    }
  }
  CHECK(stepper.step_count == (uint64_t)TICKS);
  CHECK(mt_replay_player_done(&var_player));
  CHECK(replay_sim_hash(&var_sim) == live_hash &&
        var_sim.score == live_sim.score &&
        mt_rng_u32(&var_sim.rng) == live_rng_next);

  /* 4. Negatif kontroller: bozuk dosyalar yüklü günlüğü korumalı. */
  const uint64_t keep_hash = mt_replay_hash(&loaded);
  FILE *fp = fopen(bad_path, "wb");
  CHECK(fp != NULL && fwrite("BADMAGIC", 1, 8, fp) == 8 && fclose(fp) == 0);
  CHECK(mt_replay_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_hash(&loaded) == keep_hash);

  /* Kesik olay baytları. */
  static const uint8_t kMagic[8] = {'M', 'T', 'R', 'P', 'L', 'Y', 'v', '1'};
  const uint64_t cnt1 = 1ULL;
  fp = fopen(bad_path, "wb");
  CHECK(fp != NULL && fwrite(kMagic, 1, 8, fp) == 8 &&
        fwrite(&seed, sizeof(seed), 1, fp) == 1 &&
        fwrite(&cnt1, sizeof(cnt1), 1, fp) == 1 &&
        fwrite("abc", 1, 3, fp) == 3 && fclose(fp) == 0);
  CHECK(mt_replay_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_hash(&loaded) == keep_hash);

  /* Fazladan kuyruk baytı. */
  const MtKeyEvent ev_ok = {.time_ns = 1000ULL, .key = 2U, .down = true};
  fp = fopen(bad_path, "wb");
  CHECK(fp != NULL && fwrite(kMagic, 1, 8, fp) == 8 &&
        fwrite(&seed, sizeof(seed), 1, fp) == 1 &&
        fwrite(&cnt1, sizeof(cnt1), 1, fp) == 1 &&
        fwrite(&ev_ok, sizeof(ev_ok), 1, fp) == 1 && fputc(0x55, fp) != EOF &&
        fclose(fp) == 0);
  CHECK(mt_replay_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_hash(&loaded) == keep_hash);

  /* Geriye giden zaman damgası. */
  const uint64_t cnt2 = 2ULL;
  const MtKeyEvent ev_bad_ord[2] = {
      {.time_ns = 5000ULL, .key = 2U, .down = true},
      {.time_ns = 4000ULL, .key = 2U, .down = false},
  };
  fp = fopen(bad_path, "wb");
  CHECK(fp != NULL && fwrite(kMagic, 1, 8, fp) == 8 &&
        fwrite(&seed, sizeof(seed), 1, fp) == 1 &&
        fwrite(&cnt2, sizeof(cnt2), 1, fp) == 1 &&
        fwrite(ev_bad_ord, sizeof(MtKeyEvent), 2, fp) == 2 && fclose(fp) == 0);
  CHECK(mt_replay_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_hash(&loaded) == keep_hash);

  /* key == 0 içeren bozuk olay. */
  const MtKeyEvent ev_zero = {.time_ns = 1000ULL, .key = 0U, .down = true};
  fp = fopen(bad_path, "wb");
  CHECK(fp != NULL && fwrite(kMagic, 1, 8, fp) == 8 &&
        fwrite(&seed, sizeof(seed), 1, fp) == 1 &&
        fwrite(&cnt1, sizeof(cnt1), 1, fp) == 1 &&
        fwrite(&ev_zero, sizeof(ev_zero), 1, fp) == 1 && fclose(fp) == 0);
  CHECK(mt_replay_load(bad_path, &loaded) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_replay_hash(&loaded) == keep_hash);

  /* Geriye giden up_to_ns reddi. */
  CHECK(mt_replay_player_feed(&var_player, var_in, total_ns - 1ULL, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);

  mt_input_destroy(var_in);
  mt_replay_free(&log);
  mt_replay_free(&loaded);
  (void)remove(rpath);
  (void)remove(bad_path);
  printf("C23_REPLAY_CORE_OK events=%zu replay_hash=%016llx "
         "state_hash=%016llx fps60_eq=1 var_dt_eq=1 bad_rejected=6\n",
         sizeof(kScript) / sizeof(kScript[0]),
         (unsigned long long)live_replay_hash, (unsigned long long)live_hash);
}

static MtResult host_add_score(void *ud, const int64_t *args, size_t argc,
                               int64_t *out_ret) {
  if (!ud || argc != 2 || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  int64_t *acc = (int64_t *)ud;
  *acc += args[0] * args[1];
  *out_ret = *acc;
  return MT_SUCCESS;
}

static MtResult host_fail_err(void *ud, const int64_t *args, size_t argc,
                              int64_t *out_ret) {
  (void)ud;
  (void)args;
  (void)argc;
  (void)out_ret;
  return MT_ERROR_IO;
}

static MtResult host_zero_arity(void *ud, const int64_t *args, size_t argc,
                                int64_t *out_ret) {
  (void)ud;
  (void)args;
  if (argc != 0 || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  *out_ret = 42;
  return MT_SUCCESS;
}

static void check_script_compiler_and_hosts(void) {
  int64_t host_score = 10;
  const MtVmHostBinding hosts[] = {
      {.name = "add_score", .fn = host_add_score, .arity = 2},
      {.name = "fail_now", .fn = host_fail_err, .arity = 0},
      {.name = "answer", .fn = host_zero_arity, .arity = 0},
  };
  const MtVmContext ctx = {
      .hosts = hosts,
      .host_count = 3,
      .user_data = &host_score,
  };
  const char *src =
      "// Compute boss bonus using while, if/else, mod, and host binding\n"
      "let total = 0;\n"
      "let i = 1;\n"
      "while (i <= 5) {\n"
      "  if (i % 2 == 1) {\n"
      "    total = add_score(i, 10);\n"
      "  } else {\n"
      "    total = total + i;\n"
      "  }\n"
      "  i = i + 1;\n"
      "}\n"
      "return total;\n";
  MtVmResult res = {0};
  CHECK(mt_script_eval(src, &ctx, 500, &res) == MT_SUCCESS);
  /* host_score starts 10, adds 1*10 + 3*10 + 5*10 = 90 => host_score == 100. */
  CHECK(host_score == 100);
  CHECK(res.top == 100);

  /* False-branch if/return and zero-arity host calls must jump cleanly. */
  CHECK(mt_script_eval("if (0) { return 1; }", NULL, 50, &res) == MT_SUCCESS &&
        res.top == 0);
  CHECK(mt_script_eval("if (1) { return 7; } else { return 9; }", NULL, 50,
                       &res) == MT_SUCCESS &&
        res.top == 7);
  CHECK(mt_script_eval("if (0) { return 7; } else { return 9; }", NULL, 50,
                       &res) == MT_SUCCESS &&
        res.top == 9);
  CHECK(mt_script_eval("return answer();", &ctx, 50, &res) == MT_SUCCESS &&
        res.top == 42);
  /* Host error propagates without overwriting previous result. */
  res.top = 777;
  CHECK(mt_script_eval("return fail_now();", &ctx, 50, &res) == MT_ERROR_IO);
  CHECK(res.top == 777);

  /* Expression statement with host call pops result cleanly. */
  host_score = 0;
  CHECK(mt_script_eval("add_score(3, 4); return answer();", &ctx, 50, &res) ==
        MT_SUCCESS);
  CHECK(host_score == 12 && res.top == 42);

  /* Division by zero and syntax errors must fail cleanly. */
  CHECK(mt_script_eval("return 10 / 0;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return 10 % 0;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("", NULL, 50, &res) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("// only comment\n", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("let = ;", NULL, 50, &res) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return @;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return missing_var;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("missing_var = 5;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return unknown_host(1);", &ctx, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return add_score(1);", &ctx, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return add_score(1, 2, 3);", &ctx, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("return add_score(1, , 2);", &ctx, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval("if (1) { return 1;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Step budget protects against infinite loops. */
  CHECK(mt_script_eval("while (1) { let x = 1; }", NULL, 64, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Numeric literal overflow and overlong identifier are rejected cleanly. */
  CHECK(mt_script_eval("return 99999999999999999999999;", NULL, 50, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_eval(
            "let identifier_that_is_way_too_long_for_31_chars = 1; return 0;",
            NULL, 50, &res) == MT_ERROR_INVALID_ARGUMENT);

  /* Deeply nested expressions, unary chains, and blocks hit depth cap cleanly.
   */
  char deep_parens[256];
  size_t dp = 0;
  deep_parens[dp++] = 'r';
  deep_parens[dp++] = 'e';
  deep_parens[dp++] = 't';
  deep_parens[dp++] = 'u';
  deep_parens[dp++] = 'r';
  deep_parens[dp++] = 'n';
  deep_parens[dp++] = ' ';
  for (size_t k = 0; k < 70; ++k)
    deep_parens[dp++] = '(';
  deep_parens[dp++] = '1';
  for (size_t k = 0; k < 70; ++k)
    deep_parens[dp++] = ')';
  deep_parens[dp++] = ';';
  deep_parens[dp] = '\0';
  CHECK(mt_script_eval(deep_parens, NULL, 500, &res) ==
        MT_ERROR_INVALID_ARGUMENT);

  char deep_unary[128];
  size_t du = 0;
  deep_unary[du++] = 'r';
  deep_unary[du++] = 'e';
  deep_unary[du++] = 't';
  deep_unary[du++] = 'u';
  deep_unary[du++] = 'r';
  deep_unary[du++] = 'n';
  deep_unary[du++] = ' ';
  for (size_t k = 0; k < 70; ++k)
    deep_unary[du++] = '!';
  deep_unary[du++] = '1';
  deep_unary[du++] = ';';
  deep_unary[du] = '\0';
  CHECK(mt_script_eval(deep_unary, NULL, 500, &res) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Invalid host descriptor & failed compile must zero out bytecode. */
  MtScriptBytecode bc = {.length = 99};
  const MtVmHostBinding bad_host = {
      .name = "too_many", .fn = host_add_score, .arity = 17};
  CHECK(mt_script_compile("return 1;", &bad_host, 1, &bc) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_script_compile("let a = ;", NULL, 0, &bc) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(bc.length == 0 && bc.var_count == 0);
  CHECK(mt_script_compile("let a = 7; return a;", NULL, 0, &bc) == MT_SUCCESS);
  CHECK(mt_script_find_var(&bc, "a") == 0);
  CHECK(mt_script_find_var(&bc, "nope") == -1);

  /* VM stack overflow, call-stack overflow/underflow, bad jump & null host. */
  MtVmInstr stack_ov[MT_VM_STACK_MAX + 2];
  for (size_t i = 0; i <= MT_VM_STACK_MAX; ++i)
    stack_ov[i] = (MtVmInstr){MT_VM_PUSH, (int64_t)i};
  stack_ov[MT_VM_STACK_MAX + 1] = (MtVmInstr){MT_VM_HALT, 0};
  CHECK(mt_vm_run((MtVmProgram){stack_ov, MT_VM_STACK_MAX + 2, 256}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);

  const MtVmInstr call_ov[] = {{MT_VM_CALL, 0}};
  CHECK(mt_vm_run((MtVmProgram){call_ov, 1, 256}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ret_uf[] = {{MT_VM_RET, 0}};
  CHECK(mt_vm_run((MtVmProgram){ret_uf, 1, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr bad_jmp[] = {{MT_VM_JMP, 99}};
  CHECK(mt_vm_run((MtVmProgram){bad_jmp, 1, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr bad_load[] = {{MT_VM_LOAD, MT_VM_VARS_MAX}};
  CHECK(mt_vm_run((MtVmProgram){bad_load, 1, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmHostBinding null_fn_host = {.name = "n", .fn = NULL, .arity = 0};
  const MtVmContext bad_ctx = {.hosts = &null_fn_host, .host_count = 1};
  const MtVmInstr call_null_host[] = {{MT_VM_HOST_CALL, 0}, {MT_VM_HALT, 0}};
  CHECK(mt_vm_run_ctx((MtVmProgram){call_null_host, 2, 16}, &bad_ctx, &res) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Signed 64-bit overflow and INT64_MIN edge cases are rejected cleanly. */
  const MtVmInstr ov_add[] = {{MT_VM_PUSH, INT64_MAX},
                              {MT_VM_PUSH, 1},
                              {MT_VM_ADD, 0},
                              {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_add, 4, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ov_sub[] = {{MT_VM_PUSH, INT64_MIN},
                              {MT_VM_PUSH, 1},
                              {MT_VM_SUB, 0},
                              {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_sub, 4, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ov_mul[] = {{MT_VM_PUSH, INT64_MAX},
                              {MT_VM_PUSH, 2},
                              {MT_VM_MUL, 0},
                              {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_mul, 4, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ov_neg[] = {
      {MT_VM_PUSH, INT64_MIN}, {MT_VM_NEG, 0}, {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_neg, 3, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ov_div[] = {{MT_VM_PUSH, INT64_MIN},
                              {MT_VM_PUSH, -1},
                              {MT_VM_DIV, 0},
                              {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_div, 4, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVmInstr ov_mod[] = {{MT_VM_PUSH, INT64_MIN},
                              {MT_VM_PUSH, -1},
                              {MT_VM_MOD, 0},
                              {MT_VM_HALT, 0}};
  CHECK(mt_vm_run((MtVmProgram){ov_mod, 4, 16}, &res) ==
        MT_ERROR_INVALID_ARGUMENT);
}

typedef struct {
  int64_t invokes;
  int64_t acc;
  MtResult force_err;
} Vm2HostStats;

static MtResult vm2_host_add_score(void *ud, const int64_t *args, size_t argc,
                                   int64_t *out_ret) {
  if (!ud || argc != 2U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  Vm2HostStats *st = (Vm2HostStats *)ud;
  ++st->invokes;
  if (st->force_err != MT_SUCCESS)
    return st->force_err;
  st->acc += args[0] * args[1];
  *out_ret = st->acc;
  return MT_SUCCESS;
}

static MtResult vm2_host_forbidden(void *ud, const int64_t *args, size_t argc,
                                   int64_t *out_ret) {
  (void)args;
  (void)argc;
  if (!ud || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  Vm2HostStats *st = (Vm2HostStats *)ud;
  ++st->invokes;
  *out_ret = 999;
  return MT_SUCCESS;
}

static MtResult vm2_host_ping(void *ud, const int64_t *args, size_t argc,
                              int64_t *out_ret) {
  (void)args;
  if (!ud || argc != 0U || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  Vm2HostStats *st = (Vm2HostStats *)ud;
  ++st->invokes;
  if (st->force_err != MT_SUCCESS)
    return st->force_err;
  *out_ret = st->invokes;
  return MT_SUCCESS;
}

static void check_vm2_register_and_types(void) {
  /* 32-bit ABC / ABx encode/decode round-trip and invalid opcode sentinel. */
  const MtVm2InstrAbc abc = {.op = MT_VM2_ARR_GET, .a = 5U, .b = 12U, .c = 33U};
  const MtVm2InstrAbc abc_dec = mt_vm2_decode_abc(mt_vm2_encode_abc(abc));
  CHECK(abc_dec.op == abc.op && abc_dec.a == 5U && abc_dec.b == 12U &&
        abc_dec.c == 33U);
  const MtVm2InstrAbx abx = {.op = MT_VM2_LOAD_K, .a = 7U, .bx = 513U};
  const MtVm2InstrAbx abx_dec = mt_vm2_decode_abx(mt_vm2_encode_abx(abx));
  CHECK(abx_dec.op == abx.op && abx_dec.a == 7U && abx_dec.bx == 513U);
  CHECK(mt_vm2_decode_abc(0x000000FEU).op == MT_VM2_OP_INVALID);
  CHECK(mt_vm2_decode_abx(0x000000FEU).op == MT_VM2_OP_INVALID);

  /* Typed language showcase: enum, struct, copy/mutate, fixed math, array,
     recursive fn, and nested non-clobbering calls. */
  const char *src =
      "enum Mode { Idle = 0, Boost = 5, Max }\n"
      "struct Vec2 { x: fixed; y: fixed; }\n"
      "fn fact(n: int) -> int {\n"
      "  if (n <= 1) { return 1; }\n"
      "  return n * fact(n - 1);\n"
      "}\n"
      "fn double_it(v: int) -> int { return v * 2; }\n"
      "fn add2(p: int, q: int) -> int { return p + q; }\n"
      "let fsum: fixed = 0.1 + 0.2;\n"
      "let ok_fixed: bool = (fsum == 0.3);\n"
      "let scaled: fixed = (1.5 * 2.0) / 0.5;\n"
      "let p = Vec2 { x: 1.25, y: 2.5 };\n"
      "let p_copy: Vec2 = p;\n"
      "p.x = p.x + 0.75;\n"
      "let arr = array<int, 4>(3);\n"
      "arr[0] = Mode.Max;\n"
      "arr[2] = add2(double_it(4), double_it(5));\n"
      "let total_arr: int = arr[0] + arr[1] + arr[2] + arr[3] + len(arr);\n"
      "let f10: int = fact(10);\n"
      "if (ok_fixed && scaled == 6.0 && p.x == 2.0 && p_copy.x == 1.25) {\n"
      "  return f10 + total_arr + int(scaled);\n"
      "}\n"
      "return -1;\n";
  MtVm2Program prog = {0};
  MtScript2Error err = {0};
  CHECK(mt_script2_compile(src, NULL, 0U, &prog, &err) == MT_SUCCESS);
  CHECK(prog.program_hash != 0ULL && err.line == 0U);
  CHECK(mt_script2_find_var(&prog, "fsum") >= 0);
  CHECK(mt_script2_find_var(&prog, "p") >= 0);
  CHECK(mt_script2_find_var(&prog, "missing") == -1);

  MtVm2State vm = {0};
  CHECK(mt_vm2_init(&vm, &prog, mt_vm2_sandbox_default()) == MT_SUCCESS);
  CHECK(mt_vm2_resume(&vm, &prog, NULL) == MT_SUCCESS);
  /* fact(10)=3628800, arr=[6,3,18,3] sum=30 + len=4 => 34, int(6.0)=6 */
  CHECK(vm.status == MT_VM2_STATUS_FINISHED);
  CHECK(vm.result == 3628800 + 34 + 6);

  /* Instruction-count comparison vs v1 on sum 1..100 == 5050. */
  const char *v1_sum =
      "let s = 0; let i = 1; let lim = 100; let step = 1;"
      " while (i <= lim) { s = s + i; i = i + step; } return s;";
  const char *v2_sum =
      "let s: int = 0; let i: int = 1; let lim: int = 100; let step: int = 1;"
      " while (i <= lim) { s = s + i; i = i + step; } return s;";
  MtVmResult v1_res = {0};
  CHECK(mt_script_eval(v1_sum, NULL, 4096U, &v1_res) == MT_SUCCESS &&
        v1_res.top == 5050);
  MtVm2State v2_st = {0};
  CHECK(mt_script2_eval(v2_sum, NULL, mt_vm2_sandbox_default(), &v2_st, &err) ==
            MT_SUCCESS &&
        v2_st.status == MT_VM2_STATUS_FINISHED && v2_st.result == 5050);
  CHECK(v2_st.total_steps * 2U <= v1_res.steps_executed);
  printf("VM2_BENCH_OK v1_steps=%zu v2_steps=%zu\n", v1_res.steps_executed,
         v2_st.total_steps);

  /* Checked arithmetic: div/0, INT64_MIN negation, overflow, fixed div/0. */
  MtVm2State bad_st = {0};
  CHECK(mt_script2_eval("return 10 / 0;", NULL, mt_vm2_sandbox_default(),
                        &bad_st, &err) == MT_ERROR_INVALID_ARGUMENT &&
        bad_st.status == MT_VM2_STATUS_FAULTED &&
        bad_st.fault == MT_VM2_FAULT_ARITHMETIC);
  CHECK(mt_script2_eval("return 1.5 / 0.0;", NULL, mt_vm2_sandbox_default(),
                        &bad_st, &err) == MT_ERROR_INVALID_ARGUMENT &&
        bad_st.fault == MT_VM2_FAULT_ARITHMETIC);
  CHECK(mt_script2_eval("let x: int = 9223372036854775807; return x + 1;", NULL,
                        mt_vm2_sandbox_default(), &bad_st,
                        &err) == MT_ERROR_INVALID_ARGUMENT &&
        bad_st.fault == MT_VM2_FAULT_ARITHMETIC);
  MtVm2Program min_prog = {
      .length = 4U,
      .const_count = 1U,
      .consts = {INT64_MIN},
  };
  min_prog.code[0] = mt_vm2_encode_abx((MtVm2InstrAbx){MT_VM2_LOAD_K, 0U, 0U});
  min_prog.code[1] = mt_vm2_encode_abc((MtVm2InstrAbc){MT_VM2_NEG, 1U, 0U, 0U});
  min_prog.code[2] =
      mt_vm2_encode_abc((MtVm2InstrAbc){MT_VM2_HALT, 1U, 0U, 0U});
  min_prog.length = 3U;
  CHECK(mt_vm2_program_finalize(&min_prog) == MT_SUCCESS);
  CHECK(mt_vm2_init(&bad_st, &min_prog, mt_vm2_sandbox_default()) ==
        MT_SUCCESS);
  CHECK(mt_vm2_resume(&bad_st, &min_prog, NULL) == MT_ERROR_INVALID_ARGUMENT &&
        bad_st.fault == MT_VM2_FAULT_ARITHMETIC);

  /* Out-of-bounds array index faults cleanly. */
  CHECK(mt_script2_eval("let a = array<int, 2>(1); return a[2];", NULL,
                        mt_vm2_sandbox_default(), &bad_st,
                        &err) == MT_ERROR_INVALID_ARGUMENT &&
        bad_st.fault == MT_VM2_FAULT_OUT_OF_BOUNDS);

  /* Negative compile tests: zeroed program + line > 0 diagnostic. */
  static const char *const kBadScripts[] = {
      "",
      "let x: int = 1.5;",
      "let x: int = 1 + 2.0;",
      "let x: bool = 1;",
      "if (1) { return 0; }",
      "while (2) { return 0; }",
      "let x: fixed = 1.0 % 0.5;",
      "let x: int = 1; let y: bool = x && true;",
      "let x: int = 1; let y: bool = !x;",
      "let x = 1; let x = 2;",
      "let x = missing;",
      "struct S { a: int; } let s = S { a: true };",
      "struct S { a: int; b: int; } let s = S { a: 1 };",
      "let a = array<int, 0>(1);",
      "let a = array<int, 65>(1);",
      "let a = array<int, 2>(1); return a[true];",
      "fn f(x: int) -> int { return true; }",
      "await_event(\"\");",
      "let s: fixed = 1.1234567;",
      "return 99999999999999999999999;",
  };
  for (size_t i = 0U; i < sizeof(kBadScripts) / sizeof(kBadScripts[0]); ++i) {
    MtVm2Program bad_p = {.length = 99U, .program_hash = 123ULL};
    MtScript2Error ce = {0};
    CHECK(mt_script2_compile(kBadScripts[i], NULL, 0U, &bad_p, &ce) ==
          MT_ERROR_INVALID_ARGUMENT);
    CHECK(bad_p.length == 0U && bad_p.program_hash == 0ULL);
    CHECK(ce.line > 0U && ce.message[0] != '\0');
  }
}

static void check_vm2_coroutines_and_rollback(void) {
  const char *src = "struct Boss { hp: int; phase: int; }\n"
                    "fn stage_step(bonus: int) -> int {\n"
                    "  yield bonus;\n"
                    "  wait_frames(3);\n"
                    "  wait_seconds(0.2);\n"
                    "  let dmg: int = await_event(\"door_opened\");\n"
                    "  return dmg + bonus;\n"
                    "}\n"
                    "let b = Boss { hp: 100, phase: 1 };\n"
                    "let log = array<int, 2>(7);\n"
                    "let extra: int = stage_step(5);\n"
                    "await_event(\"finish\");\n"
                    "b.hp = b.hp - extra;\n"
                    "return b.hp + log[0] + log[1];\n";
  MtVm2Program prog = {0};
  MtScript2Error err = {0};
  CHECK(mt_script2_compile(src, NULL, 0U, &prog, &err) == MT_SUCCESS);

  /* Reference run with snapshot capture at every suspended state. */
  MtVm2State vm = {0};
  CHECK(mt_vm2_init(&vm, &prog, mt_vm2_sandbox_default()) == MT_SUCCESS);
  CHECK(mt_vm2_resume(&vm, &prog, NULL) == MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_YIELDED && vm.yield_value == 5);

  uint8_t snap_yield[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap_yield_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm, snap_yield, sizeof(snap_yield),
                             &snap_yield_len) == MT_SUCCESS);
  CHECK(snap_yield_len == mt_vm2_snapshot_size(&vm));

  CHECK(mt_vm2_tick(&vm, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_WAIT_FRAMES &&
        vm.wait_frames_remaining == 3ULL);
  uint8_t snap_frames[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap_frames_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm, snap_frames, sizeof(snap_frames),
                             &snap_frames_len) == MT_SUCCESS);

  CHECK(mt_vm2_tick(&vm, &prog, NULL,
                    (MtVm2TickInput){.frames = 2U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_WAIT_FRAMES &&
        vm.wait_frames_remaining == 1ULL);
  CHECK(mt_vm2_tick(&vm, &prog, NULL,
                    (MtVm2TickInput){.frames = 1U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_WAIT_TIME &&
        vm.wait_ns_remaining == 200000000ULL);
  uint8_t snap_time[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap_time_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm, snap_time, sizeof(snap_time),
                             &snap_time_len) == MT_SUCCESS);

  /* Framerate independence across 20x10ms, 2x100ms, and 1x200ms ticks. */
  MtVm2State t_a = {0};
  MtVm2State t_b = {0};
  MtVm2State t_c = {0};
  CHECK(mt_vm2_snapshot_load(&t_a, &prog, snap_time, snap_time_len) ==
        MT_SUCCESS);
  CHECK(mt_vm2_snapshot_load(&t_b, &prog, snap_time, snap_time_len) ==
        MT_SUCCESS);
  CHECK(mt_vm2_snapshot_load(&t_c, &prog, snap_time, snap_time_len) ==
        MT_SUCCESS);
  for (int i = 0; i < 20; ++i) {
    CHECK(mt_vm2_tick(&t_a, &prog, NULL,
                      (MtVm2TickInput){.frames = 0U,
                                       .delta_ns = 10000000ULL}) == MT_SUCCESS);
  }
  for (int i = 0; i < 2; ++i) {
    CHECK(
        mt_vm2_tick(&t_b, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 100000000ULL}) ==
        MT_SUCCESS);
  }
  CHECK(mt_vm2_tick(&t_c, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 200000000ULL}) ==
        MT_SUCCESS);
  CHECK(t_a.status == MT_VM2_STATUS_WAIT_EVENT &&
        t_b.status == MT_VM2_STATUS_WAIT_EVENT &&
        t_c.status == MT_VM2_STATUS_WAIT_EVENT);
  CHECK(mt_vm2_state_hash(&t_a) == mt_vm2_state_hash(&t_b) &&
        mt_vm2_state_hash(&t_b) == mt_vm2_state_hash(&t_c));

  /* Advance reference VM into WAIT_EVENT and save snapshot. */
  CHECK(mt_vm2_tick(&vm, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 200000000ULL}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_WAIT_EVENT);
  uint8_t snap_event[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap_event_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm, snap_event, sizeof(snap_event),
                             &snap_event_len) == MT_SUCCESS);

  /* Wrong event is ignored without resuming. */
  bool delivered = true;
  CHECK(mt_vm2_signal(&vm, &prog, NULL,
                      (MtVm2Event){.name = "other_event", .payload = 123},
                      &delivered) == MT_SUCCESS &&
        !delivered && vm.status == MT_VM2_STATUS_WAIT_EVENT);

  /* Deliver matching event payload -> resumes -> awaits statement "finish". */
  CHECK(mt_vm2_signal(&vm, &prog, NULL,
                      (MtVm2Event){.name = "door_opened", .payload = 25},
                      &delivered) == MT_SUCCESS &&
        delivered && vm.status == MT_VM2_STATUS_WAIT_EVENT);
  CHECK(mt_vm2_signal(&vm, &prog, NULL,
                      (MtVm2Event){.name = "finish", .payload = 0},
                      &delivered) == MT_SUCCESS &&
        delivered && vm.status == MT_VM2_STATUS_FINISHED);
  /* b.hp = 100 - (25 + 5) = 70; + log[0](7) + log[1](7) = 84. */
  CHECK(vm.result == 84);
  const uint64_t expected_final_hash = mt_vm2_state_hash(&vm);

  /* Restore from the earliest yield snapshot and verify identical outcome. */
  MtVm2State replay = {0};
  CHECK(mt_vm2_snapshot_load(&replay, &prog, snap_yield, snap_yield_len) ==
        MT_SUCCESS);
  CHECK(mt_vm2_tick(&replay, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(mt_vm2_tick(&replay, &prog, NULL,
                    (MtVm2TickInput){.frames = 3U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(mt_vm2_tick(&replay, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 200000000ULL}) ==
        MT_SUCCESS);
  CHECK(mt_vm2_signal(&replay, &prog, NULL,
                      (MtVm2Event){.name = "door_opened", .payload = 25},
                      &delivered) == MT_SUCCESS &&
        delivered);
  CHECK(mt_vm2_signal(&replay, &prog, NULL,
                      (MtVm2Event){.name = "finish", .payload = 0},
                      &delivered) == MT_SUCCESS &&
        delivered);
  CHECK(replay.status == MT_VM2_STATUS_FINISHED && replay.result == 84);
  /* Total resume steps differ only in wait slice scheduling, so verify state
     values and event-snapshot exact hash match. */
  MtVm2State ev_restore = {0};
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, snap_event, snap_event_len) ==
        MT_SUCCESS);
  CHECK(mt_vm2_signal(&ev_restore, &prog, NULL,
                      (MtVm2Event){.name = "door_opened", .payload = 25},
                      &delivered) == MT_SUCCESS &&
        delivered);
  CHECK(mt_vm2_signal(&ev_restore, &prog, NULL,
                      (MtVm2Event){.name = "finish", .payload = 0},
                      &delivered) == MT_SUCCESS &&
        delivered);
  CHECK(mt_vm2_state_hash(&ev_restore) == expected_final_hash);

  /* Atomic carry-over across consecutive wait_seconds inside a single tick. */
  MtVm2Program carry_prog = {0};
  CHECK(mt_script2_compile("wait_seconds(0.1); wait_seconds(0.1); return 77;",
                           NULL, 0U, &carry_prog, &err) == MT_SUCCESS);
  MtVm2State carry = {0};
  CHECK(mt_vm2_init(&carry, &carry_prog, mt_vm2_sandbox_default()) ==
        MT_SUCCESS);
  CHECK(mt_vm2_resume(&carry, &carry_prog, NULL) == MT_SUCCESS &&
        carry.status == MT_VM2_STATUS_WAIT_TIME);
  CHECK(mt_vm2_tick(&carry, &carry_prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 250000000ULL}) ==
        MT_SUCCESS);
  CHECK(carry.status == MT_VM2_STATUS_FINISHED && carry.result == 77);

  /* Negative snapshot tests must leave target state untouched. */
  const uint64_t keep_hash = mt_vm2_state_hash(&ev_restore);
  uint8_t tiny[4] = {0xAAU, 0xBBU, 0xCCU, 0xDDU};
  CHECK(mt_vm2_snapshot_save(&vm, tiny, sizeof(tiny), NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(tiny[0] == 0xAAU && tiny[3] == 0xDDU);
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, snap_frames,
                             snap_frames_len - 1U) ==
        MT_ERROR_INVALID_ARGUMENT);
  uint8_t bad_snap[MT_VM2_SNAPSHOT_MAX_BYTES];
  for (size_t i = 0U; i < snap_frames_len; ++i)
    bad_snap[i] = snap_frames[i];
  bad_snap[snap_frames_len] = 0x55U;
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, bad_snap,
                             snap_frames_len + 1U) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_snap[0] ^= 0xFFU; /* bad magic */
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, bad_snap, snap_frames_len) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_snap[0] = snap_frames[0];
  bad_snap[4] ^= 0x01U; /* bad version */
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, bad_snap, snap_frames_len) ==
        MT_ERROR_INVALID_ARGUMENT);
  bad_snap[4] = snap_frames[4];
  bad_snap[snap_frames_len - 1U] ^= 0x01U; /* bad checksum */
  CHECK(mt_vm2_snapshot_load(&ev_restore, &prog, bad_snap, snap_frames_len) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_snapshot_load(&ev_restore, &carry_prog, snap_frames,
                             snap_frames_len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_state_hash(&ev_restore) == keep_hash);

  /* Negative wait arguments fault cleanly. */
  MtVm2State wfault = {0};
  CHECK(mt_script2_eval("wait_frames(-1);", NULL, mt_vm2_sandbox_default(),
                        &wfault, &err) == MT_ERROR_INVALID_ARGUMENT &&
        wfault.fault == MT_VM2_FAULT_INVALID_WAIT);
  CHECK(mt_script2_eval("wait_seconds(-0.5);", NULL, mt_vm2_sandbox_default(),
                        &wfault, &err) == MT_ERROR_INVALID_ARGUMENT &&
        wfault.fault == MT_VM2_FAULT_INVALID_WAIT);
}

static void check_vm2_sandbox_quotas(void) {
  static const MtVm2Type kTwoInts[2] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_INT};
  const MtVm2HostBinding hosts[] = {
      {.name = "add_score",
       .fn = vm2_host_add_score,
       .arity = 2U,
       .required_caps = MT_VM2_CAP_WORLD_WRITE,
       .return_type = MT_VM2_TYPE_INT,
       .param_types = kTwoInts},
      {.name = "read_fs",
       .fn = vm2_host_forbidden,
       .arity = 0U,
       .required_caps = MT_VM2_CAP_FILESYSTEM,
       .return_type = MT_VM2_TYPE_INT,
       .param_types = NULL},
      {.name = "ping",
       .fn = vm2_host_ping,
       .arity = 0U,
       .required_caps = MT_VM2_CAP_WORLD_READ,
       .return_type = MT_VM2_TYPE_INT,
       .param_types = NULL},
  };
  Vm2HostStats stats = {0};
  const MtVm2Context ctx = {
      .hosts = hosts,
      .host_count = 3U,
      .user_data = &stats,
  };
  MtScript2Error err = {0};
  MtVm2State st = {0};

  /* 1. Infinite loop hits per-resume step budget. */
  MtVm2Sandbox sb_steps = mt_vm2_sandbox_default();
  sb_steps.max_steps_per_resume = 40U;
  CHECK(mt_script2_eval("let a = 0; while (true) { a = a + 1; }", &ctx,
                        sb_steps, &st, &err) == MT_ERROR_INVALID_ARGUMENT &&
        st.status == MT_VM2_STATUS_FAULTED &&
        st.fault == MT_VM2_FAULT_STEP_BUDGET);

  /* 2. Multi-resume lifetime total step cap. */
  MtVm2Program yield_prog = {0};
  CHECK(mt_script2_compile("let i = 0; while (true) { i = i + 1; yield i; }",
                           hosts, 3U, &yield_prog, &err) == MT_SUCCESS);
  MtVm2Sandbox sb_total = mt_vm2_sandbox_default();
  sb_total.max_steps_per_resume = 100U;
  sb_total.max_total_steps = 18U;
  CHECK(mt_vm2_init(&st, &yield_prog, sb_total) == MT_SUCCESS);
  bool hit_total = false;
  for (int i = 0; i < 10; ++i) {
    const MtResult r = mt_vm2_resume(&st, &yield_prog, &ctx);
    if (r != MT_SUCCESS) {
      hit_total = (st.fault == MT_VM2_FAULT_STEP_BUDGET);
      break;
    }
  }
  CHECK(hit_total);

  /* 3. Unbounded recursion hits call depth quota. */
  MtVm2Sandbox sb_depth = mt_vm2_sandbox_default();
  sb_depth.max_call_depth = 5U;
  CHECK(mt_script2_eval("fn bomb(n: int) -> int { return bomb(n + 1); }"
                        " return bomb(0);",
                        &ctx, sb_depth, &st,
                        &err) == MT_ERROR_INVALID_ARGUMENT &&
        st.fault == MT_VM2_FAULT_CALL_DEPTH);

  /* 4. Host call burst hits max_host_calls budget. */
  stats = (Vm2HostStats){0};
  MtVm2Sandbox sb_host = mt_vm2_sandbox_default();
  sb_host.max_host_calls = 3U;
  CHECK(mt_script2_eval(
            "let i = 0; while (i < 10) { ping(); i = i + 1; } return i;", &ctx,
            sb_host, &st, &err) == MT_ERROR_INVALID_ARGUMENT &&
        st.fault == MT_VM2_FAULT_HOST_CALL_BUDGET && stats.invokes == 3);

  /* 5. Strict sandbox enforces array count and cell quotas. */
  MtVm2Sandbox sb_strict = mt_vm2_sandbox_strict();
  CHECK(mt_script2_eval("let a = array<int, 20>(1); let b = array<int, 20>(1);"
                        " let c = array<int, 20>(1); let d = array<int, 20>(1);"
                        " return len(d);",
                        &ctx, sb_strict, &st, &err) == MT_ERROR_OUT_OF_MEMORY &&
        st.fault == MT_VM2_FAULT_ARRAY_QUOTA);
  CHECK(mt_script2_eval("let a = array<int, 1>(0); let b = array<int, 1>(0);"
                        " let c = array<int, 1>(0); let d = array<int, 1>(0);"
                        " let e = array<int, 1>(0); return len(e);",
                        &ctx, sb_strict, &st, &err) == MT_ERROR_OUT_OF_MEMORY &&
        st.fault == MT_VM2_FAULT_ARRAY_QUOTA);

  /* 6. Filesystem capability denied by default without invoking callback. */
  stats = (Vm2HostStats){0};
  CHECK(mt_script2_eval("return read_fs();", &ctx, mt_vm2_sandbox_default(),
                        &st, &err) == MT_ERROR_UNSUPPORTED &&
        st.fault == MT_VM2_FAULT_CAPABILITY_DENIED && stats.invokes == 0);
  /* Explicitly granting FILESYSTEM allows the call. */
  MtVm2Sandbox sb_fs = mt_vm2_sandbox_default();
  sb_fs.allowed_caps |= MT_VM2_CAP_FILESYSTEM;
  CHECK(mt_script2_eval("return read_fs();", &ctx, sb_fs, &st, &err) ==
            MT_SUCCESS &&
        st.status == MT_VM2_STATUS_FINISHED && st.result == 999 &&
        stats.invokes == 1);

  /* 7. Host error propagates cleanly with MT_VM2_FAULT_HOST_ERROR. */
  stats = (Vm2HostStats){.force_err = MT_ERROR_IO};
  CHECK(mt_script2_eval("return add_score(2, 3);", &ctx,
                        mt_vm2_sandbox_default(), &st, &err) == MT_ERROR_IO &&
        st.fault == MT_VM2_FAULT_HOST_ERROR && stats.invokes == 1);

  /* 8. Corrupted MtVm2State is rejected cleanly without crashing. */
  MtVm2State corrupt = st;
  corrupt.call_depth = (uint8_t)(MT_VM2_CALL_STACK_MAX + 1U);
  CHECK(mt_vm2_state_hash(&corrupt) == 0ULL);
  CHECK(mt_vm2_snapshot_size(&corrupt) == 0U);
  CHECK(mt_vm2_resume(&corrupt, &yield_prog, &ctx) ==
        MT_ERROR_INVALID_ARGUMENT);
}

static void check_vm2_debugger(void) {
  const char *src = "fn inner(a: int) -> int {\n"
                    "  let b: int = a * 2;\n"
                    "  return b + 1;\n"
                    "}\n"
                    "let x: int = 4;\n"
                    "let y: int = inner(x);\n"
                    "let z: int = y + 10;\n"
                    "return z;\n";
  MtVm2Program prog = {0};
  MtScript2Error err = {0};
  CHECK(mt_script2_compile(src, NULL, 0U, &prog, &err) == MT_SUCCESS);
  CHECK(prog.func_count == 1U && prog.local_count >= 5U);

  /* Breakpoint on line 6 (call to inner), then STEP_INTO, check stack/locals,
     then STEP_OUT back to line 7, then STEP_OVER to line 8, then continue. */
  MtVm2State vm = {0};
  CHECK(mt_vm2_init(&vm, &prog, mt_vm2_sandbox_default()) == MT_SUCCESS);
  MtVm2DebugSpec spec = {
      .lines = {6U}, .count = 1U, .mode = MT_VM2_STEP_CONTINUE};
  MtVm2DebugStop stop = {0};
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS);
  CHECK(stop.hit_breakpoint && stop.line == 6U);

  /* STEP_INTO enters inner() body on line 2. */
  spec.count = 0U;
  spec.mode = MT_VM2_STEP_INTO;
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS);
  CHECK(stop.stepped && stop.line == 2U);

  MtVm2StackFrame frames[4] = {0};
  const size_t nf = mt_vm2_debug_stack(&vm, &prog, frames, 4U);
  CHECK(nf == 2U);
  CHECK(strcmp(frames[0].name, "inner") == 0 && frames[0].line == 2U);
  CHECK(strcmp(frames[1].name, "<main>") == 0 && frames[1].line == 6U);

  /* Step over line 2 so b = 8 is computed; inspect locals in frame 0 & 1. */
  spec.mode = MT_VM2_STEP_OVER;
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS);
  CHECK(stop.stepped && stop.line == 3U);

  MtVm2VarWatch locals0[8] = {0};
  const size_t nloc0 = mt_vm2_debug_locals(&vm, &prog, 0U, locals0, 8U);
  CHECK(nloc0 == 2U);
  CHECK(strcmp(locals0[0].name, "a") == 0 && locals0[0].value == 4);
  CHECK(strcmp(locals0[1].name, "b") == 0 && locals0[1].value == 8);

  MtVm2VarWatch locals1[8] = {0};
  const size_t nloc1 = mt_vm2_debug_locals(&vm, &prog, 1U, locals1, 8U);
  CHECK(nloc1 >= 1U && strcmp(locals1[0].name, "x") == 0 &&
        locals1[0].value == 4);

  /* STEP_OUT returns to <main> line 7 with y = 9. */
  spec.mode = MT_VM2_STEP_OUT;
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS);
  CHECK(stop.stepped && stop.line == 7U);

  /* Continue to completion: z = 9 + 10 = 19. */
  spec.mode = MT_VM2_STEP_CONTINUE;
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FINISHED && vm.result == 19);

  /* STEP_OVER on line 6 skips inner body directly to line 7. */
  CHECK(mt_vm2_init(&vm, &prog, mt_vm2_sandbox_default()) == MT_SUCCESS);
  spec = (MtVm2DebugSpec){
      .lines = {6U}, .count = 1U, .mode = MT_VM2_STEP_CONTINUE};
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS &&
        stop.hit_breakpoint && stop.line == 6U);
  spec.count = 0U;
  spec.mode = MT_VM2_STEP_OVER;
  CHECK(mt_vm2_debug_step(&vm, &prog, NULL, spec, &stop) == MT_SUCCESS &&
        stop.stepped && stop.line == 7U);

  /* Runtime fault reports exact faulting source line (line 3). */
  const char *fault_src = "let a: int = 10;\n"
                          "let b: int = 0;\n"
                          "let c: int = a / b;\n"
                          "return c;\n";
  MtVm2Program fprog = {0};
  CHECK(mt_script2_compile(fault_src, NULL, 0U, &fprog, &err) == MT_SUCCESS);
  CHECK(mt_vm2_init(&vm, &fprog, mt_vm2_sandbox_default()) == MT_SUCCESS);
  spec = (MtVm2DebugSpec){.mode = MT_VM2_STEP_CONTINUE};
  CHECK(mt_vm2_debug_step(&vm, &fprog, NULL, spec, &stop) ==
            MT_ERROR_INVALID_ARGUMENT &&
        vm.status == MT_VM2_STATUS_FAULTED &&
        vm.fault == MT_VM2_FAULT_ARITHMETIC && stop.line == 3U);

  /* Negative debugger argument checks. */
  CHECK(mt_vm2_debug_step(&vm, &fprog, NULL, spec, &stop) ==
        MT_ERROR_INVALID_ARGUMENT);
  spec.count = MT_VM2_BREAKPOINTS_MAX + 1U;
  CHECK(mt_vm2_debug_step(NULL, &fprog, NULL, spec, &stop) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_debug_locals(&vm, &fprog, 9U, locals0, 8U) == 0U);
  CHECK(mt_vm2_debug_stack(NULL, &fprog, frames, 4U) == 0U);
}

static void check_vm2_named_call(void) {
  const char *src = "fn zero() -> int {\n"
                    "  return 7;\n"
                    "}\n"
                    "fn one(a: int) -> int {\n"
                    "  return a + 1;\n"
                    "}\n"
                    "fn three(a: int, b: bool, c: fixed) -> int {\n"
                    "  if (b) {\n"
                    "    return a + int(c);\n"
                    "  }\n"
                    "  return a;\n"
                    "}\n"
                    "fn outer(a: int) -> int {\n"
                    "  return one(a) + zero();\n"
                    "}\n"
                    "fn co(a: int) -> int {\n"
                    "  yield a;\n"
                    "  wait_frames(2);\n"
                    "  let e: int = await_event(\"done\");\n"
                    "  return a + e;\n"
                    "}\n";
  MtVm2Program prog = {0};
  MtScript2Error err = {0};
  CHECK(mt_script2_compile(src, NULL, 0U, &prog, &err) == MT_SUCCESS);
  CHECK(prog.func_count == 5U);
  CHECK(mt_script2_find_func(&prog, "zero") == 0);
  CHECK(mt_script2_find_func(&prog, "outer") == 3);
  CHECK(mt_script2_find_func(&prog, "co") == 4);
  CHECK(mt_script2_find_func(&prog, "missing") == -1);
  CHECK(mt_script2_find_func(&prog, "") == -1);
  CHECK(mt_script2_find_func(NULL, "zero") == -1);
  CHECK(mt_script2_find_func(&prog, NULL) == -1);
  CHECK(prog.funcs[2].param_count == 3U);
  CHECK(prog.funcs[2].param_types[0] == MT_VM2_TYPE_INT);
  CHECK(prog.funcs[2].param_types[1] == MT_VM2_TYPE_BOOL);
  CHECK(prog.funcs[2].param_types[2] == MT_VM2_TYPE_FIXED);
  CHECK(prog.funcs[2].return_type == MT_VM2_TYPE_INT);
  CHECK(prog.funcs[0].return_type == MT_VM2_TYPE_INT);

  MtVm2State vm = {0};
  const MtVm2Sandbox sb = mt_vm2_sandbox_default();
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb, (MtVm2CallSpec){.name = "zero"}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FINISHED && vm.result == 7);

  const int64_t a1[1] = {41};
  CHECK(mt_vm2_call(
            &vm, &prog, NULL, sb,
            (MtVm2CallSpec){.name = "one", .args = a1, .arg_count = 1U}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FINISHED && vm.result == 42);

  const int64_t a3[3] = {10, 1, 2500000};
  const MtVm2Type t3[3] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_BOOL,
                           MT_VM2_TYPE_FIXED};
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb,
                    (MtVm2CallSpec){.name = "three",
                                    .args = a3,
                                    .arg_types = t3,
                                    .arg_count = 3U}) == MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FINISHED && vm.result == 12);

  CHECK(mt_vm2_call(
            &vm, &prog, NULL, sb,
            (MtVm2CallSpec){.name = "outer", .args = a1, .arg_count = 1U}) ==
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FINISHED && vm.result == 49);

  CHECK(
      mt_vm2_call(&vm, &prog, NULL, sb,
                  (MtVm2CallSpec){.name = "co", .args = a1, .arg_count = 1U}) ==
      MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_YIELDED && vm.yield_value == 41);
  MtVm2StackFrame frames[4] = {0};
  const size_t nf = mt_vm2_debug_stack(&vm, &prog, frames, 4U);
  CHECK(nf == 1U && strcmp(frames[0].name, "co") == 0);

  uint8_t snap[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm, snap, sizeof(snap), &snap_len) == MT_SUCCESS);
  MtVm2State vm2 = {0};
  CHECK(mt_vm2_snapshot_load(&vm2, &prog, snap, snap_len) == MT_SUCCESS);
  CHECK(vm2.status == MT_VM2_STATUS_YIELDED && vm2.yield_value == 41);
  CHECK(mt_vm2_tick(&vm2, &prog, NULL,
                    (MtVm2TickInput){.frames = 0U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(vm2.status == MT_VM2_STATUS_WAIT_FRAMES &&
        vm2.wait_frames_remaining == 2ULL);
  uint8_t snap2[MT_VM2_SNAPSHOT_MAX_BYTES];
  size_t snap2_len = 0U;
  CHECK(mt_vm2_snapshot_save(&vm2, snap2, sizeof(snap2), &snap2_len) ==
        MT_SUCCESS);
  MtVm2State vm3 = {0};
  CHECK(mt_vm2_snapshot_load(&vm3, &prog, snap2, snap2_len) == MT_SUCCESS);
  CHECK(mt_vm2_tick(&vm3, &prog, NULL,
                    (MtVm2TickInput){.frames = 2U, .delta_ns = 0ULL}) ==
        MT_SUCCESS);
  CHECK(vm3.status == MT_VM2_STATUS_WAIT_EVENT);
  bool delivered = false;
  CHECK(mt_vm2_signal(&vm3, &prog, NULL,
                      (MtVm2Event){.name = "done", .payload = 25},
                      &delivered) == MT_SUCCESS &&
        delivered);
  CHECK(vm3.status == MT_VM2_STATUS_FINISHED && vm3.result == 66);

  /* Rejections. */
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb, (MtVm2CallSpec){.name = "nope"}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb, (MtVm2CallSpec){.name = "one"}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_call(
            &vm, &prog, NULL, sb,
            (MtVm2CallSpec){.name = "one", .args = a1, .arg_count = 2U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  const MtVm2Type bad_type[1] = {MT_VM2_TYPE_BOOL};
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb,
                    (MtVm2CallSpec){.name = "one",
                                    .args = a1,
                                    .arg_types = bad_type,
                                    .arg_count = 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  const int64_t bad_bool[3] = {10, 2, 2500000};
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb,
                    (MtVm2CallSpec){
                        .name = "three", .args = bad_bool, .arg_count = 3U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtVm2Sandbox no_depth = sb;
  no_depth.max_call_depth = 0U;
  CHECK(mt_vm2_call(
            &vm, &prog, NULL, no_depth,
            (MtVm2CallSpec){.name = "one", .args = a1, .arg_count = 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_call(&vm, &prog, NULL, sb,
                    (MtVm2CallSpec){.name = "one", .arg_count = 1U}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_call(NULL, &prog, NULL, sb, (MtVm2CallSpec){.name = "zero"}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_vm2_call(&vm, NULL, NULL, sb, (MtVm2CallSpec){.name = "zero"}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtVm2Sandbox tiny = sb;
  tiny.max_steps_per_resume = 1U;
  CHECK(mt_vm2_call(
            &vm, &prog, NULL, tiny,
            (MtVm2CallSpec){.name = "outer", .args = a1, .arg_count = 1U}) !=
        MT_SUCCESS);
  CHECK(vm.status == MT_VM2_STATUS_FAULTED &&
        vm.fault == MT_VM2_FAULT_STEP_BUDGET);
}

int main(void) {
  check_vm_and_hotreload();
  check_script_compiler_and_hosts();
  check_replay_and_netsim();
  check_c23_game_replay_determinism();
  check_vm2_register_and_types();
  check_vm2_coroutines_and_rollback();
  check_vm2_sandbox_quotas();
  check_vm2_debugger();
  check_vm2_named_call();
  return 0;
}
