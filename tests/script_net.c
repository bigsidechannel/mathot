#include <float.h>
#include <limits.h>
#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdio.h>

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

int main(void) {
  check_vm_and_hotreload();
  check_script_compiler_and_hosts();
  check_replay_and_netsim();
  check_c23_game_replay_determinism();
  return 0;
}
