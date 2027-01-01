#include "engine_systems.h"

#define REQUIRE(expr)                                                          \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fputs("reload failed: " #expr "\n", stderr);                             \
      studio_hot_module_unload(&module);                                       \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static void report(MtSdk2D *sdk, int64_t value) {
  *(int64_t *)sdk->host_priv = value;
}

int main(int argc, char **argv) {
  StudioHotModule module = {0};
  int ticks = 0;
  REQUIRE(argc == 5);
  REQUIRE(studio_hot_module_load_so(&module, argv[1], &ticks));
  REQUIRE(module.api.on_step);
  module.api.on_step(&ticks, 0.0f);
  REQUIRE(ticks == 1);
  studio_hot_module_unload(&module);

  int64_t value = 0;
  MtSdk2D sdk = {
      .abi_version = MT_SDK2D_ABI_V1, .host_priv = &value, .score_add = report};
  REQUIRE(studio_hot_module_load_so(&module, argv[2], &sdk));
  REQUIRE(module.api.on_step);
  module.api.on_step(&sdk, 0.0f);
  REQUIRE(value == 41);
  const unsigned generation = module.reload_generation;
  REQUIRE(!studio_hot_module_load_so(&module, argv[4], &sdk));
  REQUIRE(module.loaded && module.reload_generation == generation);
  module.api.on_step(&sdk, 0.0f);
  REQUIRE(value == 42);
  REQUIRE(studio_hot_module_load_so(&module, argv[3], &sdk));
  REQUIRE(module.reload_generation == generation + 1 && module.api.on_step);
  module.api.on_step(&sdk, 0.0f);
  REQUIRE(value == 4207);
  studio_hot_module_unload(&module);
  REQUIRE(!module.loaded && !module.api.on_step);
  return 0;
}
