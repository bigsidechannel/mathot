#ifdef _WIN32
#define FIXTURE_EXPORT __declspec(dllexport)
#else
#define FIXTURE_EXPORT __attribute__((visibility("default")))
#endif

#ifdef FIXTURE_legacy
/* Freeze the original table independently of the current SDK header. */
#include <stdbool.h>
#include <stddef.h>
typedef struct {
  int abi_version;
  bool (*on_init)(void *);
  void (*on_step)(void *, float);
  size_t (*on_save_state)(void *, void *, size_t);
  bool (*on_restore_state)(void *, const void *, size_t);
} MtHotModuleApi;
static void legacy_step(void *ctx, float dt) {
  (void)dt;
  ++*(int *)ctx;
}
FIXTURE_EXPORT const MtHotModuleApi *mathot_hot_module_api(void) {
  static const MtHotModuleApi api = {.abi_version = 1, .on_step = legacy_step};
  return &api;
}
#else
#include "mathot_sdk2d.h"

typedef struct {
#ifdef FIXTURE_second
  int bonus;
  float changed;
#else
  unsigned int changed;
#endif
  int score;
} GameState;
static GameState state;

static const MtSdkStateSchema *schema(void *ctx) {
  (void)ctx;
  static const MtSdkFieldDesc fields[] = {
#ifdef FIXTURE_second
      MT_EXPORT_FIELD(GameState, bonus),
#endif
      MT_EXPORT_FIELD(GameState, score),
      MT_EXPORT_FIELD(GameState, changed),
#ifdef FIXTURE_invalid
      MT_EXPORT_FIELD(GameState, score),
#endif
  };
  static const MtSdkStateSchema layout = {.fields = fields,
                                          .field_count =
                                              sizeof fields / sizeof fields[0],
                                          .state = &state,
                                          .state_size = sizeof state};
  return &layout;
}

static bool init(void *ctx) {
  (void)ctx;
#ifdef FIXTURE_second
  state = (GameState){.bonus = 7, .changed = 1.5f};
#else
  state = (GameState){.score = 40, .changed = 99};
#endif
  return true;
}

static void step(void *ctx, float dt) {
  (void)dt;
  MtSdk2D *sdk = ctx;
#ifdef FIXTURE_second
  if (state.changed == 1.5f)
    sdk->score_add(sdk, state.score * 100 + state.bonus);
#else
  sdk->score_add(sdk, ++state.score);
#endif
}

FIXTURE_EXPORT const MtHotModuleApi *mathot_hot_module_api(void) {
  static const MtHotModuleApi api = {.abi_version = MT_SDK2D_ABI_V2,
                                     .on_init = init,
                                     .on_step = step,
                                     .state_schema = schema};
  return &api;
}
#endif
