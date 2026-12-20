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
  mt_netsim_destroy(sim);
}

int main(void) {
  check_vm_and_hotreload();
  check_replay_and_netsim();
  return 0;
}
