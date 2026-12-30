#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void check_save_roundtrip_and_corruption(void) {
  const char *path = "mathot_test_save_v1.sav";
  const char *missing = "mathot_missing_save_does_not_exist.sav";
  (void)remove(path);
  (void)remove(missing);

  MtSave *save = NULL;
  CHECK(mt_save_create(&save) == MT_SUCCESS);
  CHECK(mt_save_set(save, "score.best",
                    (MtSaveValue){.type = MT_SAVE_INT, .integer = 4200}) ==
        MT_SUCCESS);
  CHECK(mt_save_set(save, "audio.volume",
                    (MtSaveValue){.type = MT_SAVE_NUMBER, .number = 0.75}) ==
        MT_SUCCESS);
  CHECK(mt_save_set(save, "video.vsync",
                    (MtSaveValue){.type = MT_SAVE_BOOL, .boolean = true}) ==
        MT_SUCCESS);
  CHECK(mt_save_set(save, "player.name",
                    (MtSaveValue){.type = MT_SAVE_STRING,
                                  .string = "Melih\\Yörünge\nSatır2"}) ==
        MT_SUCCESS);
  CHECK(mt_save_count(save) == 4);

  /* Geçersiz anahtar veya NaN reddedilmeli. */
  CHECK(
      mt_save_set(save, "", (MtSaveValue){.type = MT_SAVE_INT, .integer = 1}) ==
      MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_save_set(save, "bad key",
                    (MtSaveValue){.type = MT_SAVE_INT, .integer = 1}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_save_set(save, "audio.volume",
                    (MtSaveValue){.type = MT_SAVE_NUMBER, .number = NAN}) ==
        MT_ERROR_INVALID_ARGUMENT);

  CHECK(mt_save_write_file(save, path) == MT_SUCCESS);
  mt_save_destroy(save);

  MtSave *loaded = NULL;
  CHECK(mt_save_read_file(path, &loaded) == MT_SUCCESS);
  CHECK(mt_save_count(loaded) == 4);

  int64_t score = 0;
  double volume = 0.0;
  bool vsync = false;
  const char *name = NULL;
  CHECK(mt_save_get_int(loaded, "score.best", &score) == MT_SUCCESS &&
        score == 4200);
  CHECK(mt_save_get_number(loaded, "audio.volume", &volume) == MT_SUCCESS &&
        fabs(volume - 0.75) < 1e-12);
  CHECK(mt_save_get_bool(loaded, "video.vsync", &vsync) == MT_SUCCESS && vsync);
  CHECK(mt_save_get_string(loaded, "player.name", &name) == MT_SUCCESS &&
        strcmp(name, "Melih\\Yörünge\nSatır2") == 0);

  /* Eksik anahtar ve tür uyuşmazlığı çıktıyı korumalı. */
  score = 99;
  CHECK(mt_save_get_int(loaded, "audio.volume", &score) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_save_get_int(loaded, "missing.key", &score) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(score == 99);
  mt_save_destroy(loaded);

  /* Eksik dosya -> MT_ERROR_IO */
  MtSave *sentinel = NULL;
  CHECK(mt_save_read_file(missing, &sentinel) == MT_ERROR_IO);
  CHECK(sentinel == NULL);

  /* Bozuk sağlama toplamı -> MT_ERROR_INVALID_ARGUMENT */
  FILE *fp = fopen(path, "r+b");
  CHECK(fp != NULL);
  CHECK(fseek(fp, -2, SEEK_END) == 0);
  CHECK(fputc('X', fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_save_read_file(path, &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel == NULL);

  /* Desteklenmeyen sürüm başlığı -> MT_ERROR_INVALID_ARGUMENT */
  fp = fopen(path, "wb");
  CHECK(fp != NULL);
  CHECK(fputs("mathot-save-v99\nchecksum=0000000000000000\n", fp) != EOF);
  CHECK(fclose(fp) == 0);
  CHECK(mt_save_read_file(path, &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel == NULL);

  (void)remove(path);
}

static void check_gamepad_and_keyboard_coexistence(void) {
  MtInput *input = NULL;
  const uint64_t step_ns = 10000000ULL;
  CHECK(mt_input_create(step_ns, &input) == MT_SUCCESS);

  /* Aynı eylem (0) hem klavye tuşu 44'e hem kumanda SOUTH düğmesine bağlı. */
  CHECK(mt_input_bind(input, 44, 0) == MT_SUCCESS);
  CHECK(mt_input_bind_gamepad(input, MT_PAD_SOUTH, 0) == MT_SUCCESS);
  CHECK(mt_input_bind_gamepad(input, MT_PAD_DPAD_RIGHT, 1) == MT_SUCCESS);

  /* Bağlı olmayan kumandadan olay reddedilmeli. */
  CHECK(!mt_input_gamepad_connected(input, 1));
  CHECK(mt_input_push_gamepad(input, (MtGamepadEvent){.time_ns = 1000000ULL,
                                                      .device_id = 1,
                                                      .button = MT_PAD_SOUTH,
                                                      .down = true}) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Kumanda bağla, klavye + kumanda birlikte bas. */
  CHECK(mt_input_gamepad_connect(input, 1) == MT_SUCCESS);
  CHECK(mt_input_gamepad_connected(input, 1));

  CHECK(mt_input_push(input, (MtKeyEvent){.time_ns = 2000000ULL,
                                          .key = 44,
                                          .down = true}) == MT_SUCCESS);
  CHECK(mt_input_push_gamepad(input, (MtGamepadEvent){.time_ns = 4000000ULL,
                                                      .device_id = 1,
                                                      .button = MT_PAD_SOUTH,
                                                      .down = true}) ==
        MT_SUCCESS);
  CHECK(mt_input_push_gamepad(input,
                              (MtGamepadEvent){.time_ns = 5000000ULL,
                                               .device_id = 1,
                                               .button = MT_PAD_DPAD_RIGHT,
                                               .down = true}) == MT_SUCCESS);

  MtStep step = {0};
  CHECK(mt_input_step(input, step_ns, &step));
  /* Aynı eylemde klavye + kumanda basışı tek basış (1) ve held=true üretmeli.
   */
  CHECK(step.actions[0].presses == 1 && step.actions[0].held);
  CHECK(step.actions[1].presses == 1 && step.actions[1].held);

  /* Kumanda ayrıldığında basılı düğmeleri otomatik bırakılmalı;
   * ama klavye hâlâ basılı olduğu için eylem 0 held=true, eylem 1 held=false!
   */
  CHECK(mt_input_gamepad_disconnect(
            input, (MtGamepadDisconnect){
                       .device_id = 1, .time_ns = 12000000ULL}) == MT_SUCCESS);
  CHECK(!mt_input_gamepad_connected(input, 1));
  CHECK(mt_input_step(input, 2 * step_ns, &step));
  CHECK(step.actions[0].presses == 0 && step.actions[0].held);
  CHECK(step.actions[1].presses == 0 && !step.actions[1].held);

  /* Klavye bırakılınca eylem 0 da serbest kalmalı. */
  CHECK(mt_input_push(input, (MtKeyEvent){.time_ns = 25000000ULL,
                                          .key = 44,
                                          .down = false}) == MT_SUCCESS);
  CHECK(mt_input_step(input, 3 * step_ns, &step));
  CHECK(step.actions[0].presses == 0 && !step.actions[0].held);

  mt_input_destroy(input);
}

typedef struct {
  double pos_x;
  double pos_y;
  double vel_x;
  int64_t score;
  int64_t collected_mask;
  int64_t difficulty_mult;
} MigrationSimState;

static void migration_sim_step(MigrationSimState *st, int dir, bool jump) {
  const double accel = (double)dir * 0.5;
  st->vel_x = st->vel_x * 0.75 + accel;
  st->pos_x += st->vel_x;
  if (jump && st->pos_y == 0.0)
    st->pos_y = 1.25;
  else if (st->pos_y > 0.0)
    st->pos_y = st->pos_y > 0.25 ? st->pos_y - 0.25 : 0.0;

  for (int i = 0; i < 3; ++i) {
    const int64_t bit = INT64_C(1) << i;
    const double target_x = (double)(i + 1) * 1.5;
    if ((st->collected_mask & bit) == 0 && fabs(st->pos_x - target_x) < 0.75) {
      st->collected_mask |= bit;
      st->score += 10 * st->difficulty_mult;
    }
  }
}

static uint64_t migration_sim_hash(const MigrationSimState *st) {
  uint64_t h = 14695981039346656037ULL;
  const unsigned char *p = (const unsigned char *)st;
  for (size_t i = 0; i < sizeof(*st); ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static MtResult migrate_v1_to_v2(MtSave *save, MtSaveMigrateInfo info) {
  int *calls = (int *)info.user_data;
  if (calls != NULL)
    ++(*calls);
  if (info.from_version != 1U || info.target_version != 2U)
    return MT_ERROR_INVALID_ARGUMENT;

  int64_t points = 0;
  double hx = 0.0;
  double hy = 0.0;
  double vx = 0.0;
  MtResult res = mt_save_get_int(save, "points", &points);
  if (res == MT_SUCCESS)
    res = mt_save_get_number(save, "hero_x", &hx);
  if (res == MT_SUCCESS)
    res = mt_save_get_number(save, "hero_y", &hy);
  if (res == MT_SUCCESS)
    res = mt_save_get_number(save, "vel_x", &vx);
  if (res != MT_SUCCESS)
    return res;

  res = mt_save_set(save, "score",
                    (MtSaveValue){.type = MT_SAVE_INT, .integer = points});
  if (res == MT_SUCCESS)
    res = mt_save_set(save, "pos.x",
                      (MtSaveValue){.type = MT_SAVE_NUMBER, .number = hx});
  if (res == MT_SUCCESS)
    res = mt_save_set(save, "pos.y",
                      (MtSaveValue){.type = MT_SAVE_NUMBER, .number = hy});
  if (res == MT_SUCCESS)
    res = mt_save_set(save, "vel.x",
                      (MtSaveValue){.type = MT_SAVE_NUMBER, .number = vx});
  if (res == MT_SUCCESS)
    res =
        mt_save_set(save, "difficulty",
                    (MtSaveValue){.type = MT_SAVE_STRING, .string = "normal"});
  if (res == MT_SUCCESS)
    res = mt_save_remove(save, "points");
  if (res == MT_SUCCESS)
    res = mt_save_remove(save, "hero_x");
  if (res == MT_SUCCESS)
    res = mt_save_remove(save, "hero_y");
  if (res == MT_SUCCESS)
    res = mt_save_remove(save, "vel_x");
  return res;
}

static MtResult migrate_always_fail(MtSave *save, MtSaveMigrateInfo info) {
  (void)save;
  (void)info;
  return MT_ERROR_INVALID_ARGUMENT;
}

static void restore_sim_from_v2(const MtSave *save, MigrationSimState *out) {
  const char *diff = NULL;
  CHECK(mt_save_get_number(save, "pos.x", &out->pos_x) == MT_SUCCESS);
  CHECK(mt_save_get_number(save, "pos.y", &out->pos_y) == MT_SUCCESS);
  CHECK(mt_save_get_number(save, "vel.x", &out->vel_x) == MT_SUCCESS);
  CHECK(mt_save_get_int(save, "score", &out->score) == MT_SUCCESS);
  CHECK(mt_save_get_int(save, "collected_mask", &out->collected_mask) ==
        MT_SUCCESS);
  CHECK(mt_save_get_string(save, "difficulty", &diff) == MT_SUCCESS);
  out->difficulty_mult = strcmp(diff, "hard") == 0 ? 2 : 1;
}

static uint64_t save_fnv_body(const char *text) {
  uint64_t h = 14695981039346656037ULL;
  for (const unsigned char *p = (const unsigned char *)text; *p != '\0'; ++p) {
    h ^= (uint64_t)*p;
    h *= 1099511628211ULL;
  }
  return h;
}

static void write_raw_save_text(const char *path, const char *data,
                                size_t len) {
  FILE *fp = fopen(path, "wb");
  CHECK(fp != NULL);
  CHECK(fwrite(data, 1, len, fp) == len);
  CHECK(fclose(fp) == 0);
}

static void check_save_version_migration_and_behavior(void) {
  const char *p_v1 = "mathot_mig_v1.sav";
  const char *p_v1_def = "mathot_mig_v1_def.sav";
  const char *p_v2 = "mathot_mig_v2.sav";
  const char *p_v2_re = "mathot_mig_v2_re.sav";
  const char *p_bad = "mathot_mig_bad.sav";
  (void)remove(p_v1);
  (void)remove(p_v1_def);
  (void)remove(p_v2);
  (void)remove(p_v2_re);
  (void)remove(p_bad);

  MigrationSimState checkpoint = {.difficulty_mult = 1};
  for (int t = 0; t < 20; ++t)
    migration_sim_step(&checkpoint, t < 12 ? 1 : 0, t == 6);

  MtSave *s_v1 = NULL;
  CHECK(mt_save_create(&s_v1) == MT_SUCCESS);
  CHECK(mt_save_version(s_v1) == 1U);
  CHECK(mt_save_set(s_v1, "points",
                    (MtSaveValue){.type = MT_SAVE_INT,
                                  .integer = checkpoint.score}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v1, "hero_x",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.pos_x}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v1, "hero_y",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.pos_y}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v1, "vel_x",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.vel_x}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v1, "collected_mask",
                    (MtSaveValue){.type = MT_SAVE_INT,
                                  .integer = checkpoint.collected_mask}) ==
        MT_SUCCESS);
  CHECK(mt_save_write_versioned(s_v1, 1U, p_v1) == MT_SUCCESS);
  CHECK(mt_save_write_file(s_v1, p_v1_def) == MT_SUCCESS);
  MtSave *check_def = NULL;
  CHECK(mt_save_read_file(p_v1_def, &check_def) == MT_SUCCESS);
  CHECK(mt_save_equal((MtSavePair){s_v1, check_def}));
  mt_save_destroy(check_def);
  mt_save_destroy(s_v1);

  MtSave *s_v2 = NULL;
  CHECK(mt_save_create(&s_v2) == MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "score",
                    (MtSaveValue){.type = MT_SAVE_INT,
                                  .integer = checkpoint.score}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "pos.x",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.pos_x}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "pos.y",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.pos_y}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "vel.x",
                    (MtSaveValue){.type = MT_SAVE_NUMBER,
                                  .number = checkpoint.vel_x}) == MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "collected_mask",
                    (MtSaveValue){.type = MT_SAVE_INT,
                                  .integer = checkpoint.collected_mask}) ==
        MT_SUCCESS);
  CHECK(mt_save_set(s_v2, "difficulty",
                    (MtSaveValue){.type = MT_SAVE_STRING,
                                  .string = "normal"}) == MT_SUCCESS);
  CHECK(mt_save_write_versioned(s_v2, 2U, p_v2) == MT_SUCCESS);
  mt_save_destroy(s_v2);

  int calls1 = 0;
  uint32_t src1 = 99U;
  MtSave *loaded_v1 = NULL;
  CHECK(mt_save_read_migrated(p_v1,
                              (MtSaveReadOptions){.min_version = 1U,
                                                  .target_version = 2U,
                                                  .migrate = migrate_v1_to_v2,
                                                  .user_data = &calls1},
                              &loaded_v1, &src1) == MT_SUCCESS);
  CHECK(src1 == 1U && mt_save_version(loaded_v1) == 2U && calls1 == 1);
  int64_t dummy_i = 0;
  CHECK(mt_save_get_int(loaded_v1, "points", &dummy_i) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_save_remove(loaded_v1, "missing") == MT_ERROR_INVALID_ARGUMENT);

  int calls2 = 0;
  uint32_t src2 = 99U;
  MtSave *loaded_v2 = NULL;
  CHECK(mt_save_read_migrated(p_v2,
                              (MtSaveReadOptions){.min_version = 1U,
                                                  .target_version = 2U,
                                                  .migrate = migrate_v1_to_v2,
                                                  .user_data = &calls2},
                              &loaded_v2, &src2) == MT_SUCCESS);
  CHECK(src2 == 2U && mt_save_version(loaded_v2) == 2U && calls2 == 0);
  CHECK(mt_save_equal((MtSavePair){loaded_v1, loaded_v2}));

  MigrationSimState sim1 = {0};
  MigrationSimState sim2 = {0};
  restore_sim_from_v2(loaded_v1, &sim1);
  restore_sim_from_v2(loaded_v2, &sim2);
  for (int t = 0; t < 40; ++t) {
    const int dir = t < 20 ? 1 : (t < 30 ? -1 : 1);
    const bool jump = (t == 5 || t == 25);
    migration_sim_step(&sim1, dir, jump);
    migration_sim_step(&sim2, dir, jump);
  }
  const uint64_t h1 = migration_sim_hash(&sim1);
  const uint64_t h2 = migration_sim_hash(&sim2);
  CHECK(h1 == h2 && sim1.score == sim2.score &&
        sim1.collected_mask == sim2.collected_mask);

  CHECK(mt_save_write_versioned(loaded_v1, 2U, p_v2_re) == MT_SUCCESS);
  MtSave *reloaded_v2 = NULL;
  uint32_t src_re = 0U;
  CHECK(mt_save_read_migrated(
            p_v2_re,
            (MtSaveReadOptions){.min_version = 2U, .target_version = 2U},
            &reloaded_v2, &src_re) == MT_SUCCESS);
  CHECK(src_re == 2U && mt_save_equal((MtSavePair){loaded_v2, reloaded_v2}));
  mt_save_destroy(reloaded_v2);
  mt_save_destroy(loaded_v1);
  mt_save_destroy(loaded_v2);

  /* Negatif kontroller: tümü out=NULL ve sentinel sürüm değerini korumalı. */
  MtSave *neg = NULL;
  uint32_t sentinel_ver = 77U;
  /* 1. Geçerli sağlama toplamlı v3 -> target_version=2 reddeder. */
  const char *body_v3 = "i score=5\n";
  char buf_v3[128];
  const int nv3 =
      snprintf(buf_v3, sizeof(buf_v3), "mathot-save-v3\nchecksum=%016llx\n%s",
               (unsigned long long)save_fnv_body(body_v3), body_v3);
  CHECK(nv3 > 0);
  write_raw_save_text(p_bad, buf_v3, (size_t)nv3);
  CHECK(mt_save_read_migrated(
            p_bad, (MtSaveReadOptions){.min_version = 1U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(neg == NULL && sentinel_ver == 77U);

  /* 2. Geçerli v1 -> min_version=2 reddeder. */
  CHECK(mt_save_read_migrated(
            p_v1, (MtSaveReadOptions){.min_version = 2U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(neg == NULL && sentinel_ver == 77U);

  /* 3. Geçerli v2 -> mt_save_read_file (v1) ve target_version=1 reddeder. */
  CHECK(mt_save_read_file(p_v2, &neg) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_save_read_migrated(
            p_v2, (MtSaveReadOptions){.min_version = 1U, .target_version = 1U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(neg == NULL && sentinel_ver == 77U);

  /* 4. Bozuk v2 sağlama toplamı. */
  const char *corrupt_v2 =
      "mathot-save-v2\nchecksum=0000000000000000\ni score=5\n";
  write_raw_save_text(p_bad, corrupt_v2, strlen(corrupt_v2));
  CHECK(mt_save_read_migrated(
            p_bad, (MtSaveReadOptions){.min_version = 1U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(neg == NULL && sentinel_ver == 77U);

  /* 5. Öncü sıfırlı v02 ve v0. */
  const char *lead_zero = "mathot-save-v02\nchecksum=%016llx\ni score=5\n";
  char buf_lz[128];
  const int nlz = snprintf(buf_lz, sizeof(buf_lz), lead_zero,
                           (unsigned long long)save_fnv_body(body_v3));
  CHECK(nlz > 0);
  write_raw_save_text(p_bad, buf_lz, (size_t)nlz);
  CHECK(mt_save_read_migrated(
            p_bad, (MtSaveReadOptions){.min_version = 1U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  const char *ver_zero = "mathot-save-v0\nchecksum=%016llx\ni score=5\n";
  const int nvz = snprintf(buf_lz, sizeof(buf_lz), ver_zero,
                           (unsigned long long)save_fnv_body(body_v3));
  CHECK(nvz > 0);
  write_raw_save_text(p_bad, buf_lz, (size_t)nvz);
  CHECK(mt_save_read_migrated(
            p_bad, (MtSaveReadOptions){.min_version = 1U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);

  /* 6. Gömülü NUL baytı. */
  static const char nul_buf[] =
      "mathot-save-v1\nchecksum=0000000000000000\ns a=x\0y\n";
  write_raw_save_text(p_bad, nul_buf, sizeof(nul_buf) - 1U);
  CHECK(mt_save_read_migrated(
            p_bad, (MtSaveReadOptions){.min_version = 1U, .target_version = 2U},
            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);

  /* 7. Başarısız göç geri çağrısı hata döndürmeli ve bellek sızdırmamalı. */
  CHECK(
      mt_save_read_migrated(p_v1,
                            (MtSaveReadOptions){.min_version = 1U,
                                                .target_version = 2U,
                                                .migrate = migrate_always_fail},
                            &neg, &sentinel_ver) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(neg == NULL && sentinel_ver == 77U);

  (void)remove(p_v1);
  (void)remove(p_v1_def);
  (void)remove(p_v2);
  (void)remove(p_v2_re);
  (void)remove(p_bad);
  printf("SAVE_MIGRATION_CORE_OK v1_src=1 v2_src=2 equal=1 sim_hash=%016llx "
         "rejected=7\n",
         (unsigned long long)h1);
}

int main(void) {
  check_save_roundtrip_and_corruption();
  check_gamepad_and_keyboard_coexistence();
  check_save_version_migration_and_behavior();
  return 0;
}
