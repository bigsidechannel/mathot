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

int main(void) {
  check_save_roundtrip_and_corruption();
  check_gamepad_and_keyboard_coexistence();
  return 0;
}
