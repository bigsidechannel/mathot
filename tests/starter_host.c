/* Link each generated C23 starter (and the two SDK guides) to this minimal
 * host. Loading the exported pointer and invoking it catches ABI drift that
 * compiling a shared library alone cannot detect. */
#include "mathot_sdk2d.h"
#include "check.h"
#include <math.h>
#include <string.h>

const MtHotModuleApi *mathot_hot_module_api(void);

typedef struct {
  MtSdkVec2 pos;
  int64_t score;
  bool pressed;
  bool present;
} Host;

static uint64_t find_player(const MtSdk2D *sdk, const char *name) {
  const Host *host = sdk->host_priv;
  return host->present && strcmp(name, "Player") == 0 ? 42U : 0U;
}

static MtSdkVec2 read_position(const MtSdk2D *sdk, uint64_t id) {
  CHECK(id == 42);
  return ((const Host *)sdk->host_priv)->pos;
}

static bool write_position(MtSdk2D *sdk, uint64_t id, MtSdkVec2 pos) {
  CHECK(id == 42 && isfinite(pos.x) && isfinite(pos.y));
  ((Host *)sdk->host_priv)->pos = pos;
  return true;
}

static MtSdkVec2 axis(const MtSdk2D *sdk, const char *left, const char *right,
                      const char *down, const char *up) {
  CHECK(sdk && strcmp(left, "MoveLeft") == 0 &&
        strcmp(right, "MoveRight") == 0);
  CHECK(strcmp(down, "MoveDown") == 0 && strcmp(up, "MoveUp") == 0);
  return (MtSdkVec2){0.6f, 0.8f};
}

static bool pressed(const MtSdk2D *sdk, const char *name) {
  CHECK(strcmp(name, "Interact") == 0 || strcmp(name, "Jump") == 0);
  return ((const Host *)sdk->host_priv)->pressed;
}

static void add(MtSdk2D *sdk, int64_t delta) {
  ((Host *)sdk->host_priv)->score += delta;
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  const bool v2 = strcmp(argv[1], "guide-v2") == 0;
  const bool guide = v2 || strcmp(argv[1], "guide") == 0;
  const bool stationary = strcmp(argv[1], "stationary") == 0;
  const bool platform = strcmp(argv[1], "platform") == 0;
  Host host = {.pos = {0.0f, -1.25f}, .pressed = true};
  MtSdk2D sdk = {.host_priv = &host,
                 .node_find = find_player,
                 .node_get_pos = read_position,
                 .node_set_pos = write_position,
                 .input_axis2d = axis,
                 .input_pressed = pressed,
                 .score_add = add};
  const MtHotModuleApi *api = mathot_hot_module_api();
  CHECK(api && api->abi_version == (v2 ? MT_SDK2D_ABI_V2 : MT_SDK2D_ABI_V1));
  CHECK(api->on_init && api->on_step && api->on_save_state &&
        api->on_restore_state);
  CHECK(!api->on_init(NULL) && !api->on_init(&sdk));
  sdk.abi_version = MT_SDK2D_ABI_V1;
  if (!guide)
    CHECK(!api->on_init(&sdk));
  host.present = true;
  CHECK(api->on_init(&sdk));
  api->on_step(NULL, 1.0f / 60.0f);
  api->on_step(&sdk, 1.0f / 60.0f);
  if (v2) {
    CHECK(api->state_schema);
    const MtSdkStateSchema *layout = api->state_schema(&sdk);
    CHECK(layout && layout->field_count == 3 && layout->state);
    CHECK(layout->fields[0].type == MT_SDK_FIELD_U32 &&
          strcmp(layout->fields[0].name, "jumps") == 0);
    CHECK(layout->fields[1].type == MT_SDK_FIELD_F32 &&
          layout->fields[2].type == MT_SDK_FIELD_BOOL);
    CHECK(*(const unsigned *)layout->state == 1U);
  }
  host.pressed = false;
  if (stationary || guide) {
    CHECK(host.score == 1 && host.pos.x == 0.0f && host.pos.y == -1.25f);
  } else {
    CHECK(host.pos.x > 0.0f && host.pos.x < 0.11f);
    CHECK(host.pos.y > -1.25f && host.pos.y < -1.0f);
  }
  unsigned char bytes[4096] = {0};
  CHECK(!api->on_save_state(&sdk, NULL, sizeof bytes));
  CHECK(!api->on_save_state(&sdk, bytes, 1));
  const size_t count = api->on_save_state(&sdk, bytes, sizeof bytes);
  CHECK(count > 0 && count <= sizeof bytes);
  CHECK(!api->on_restore_state(&sdk, bytes, count - 1));
  CHECK(!api->on_restore_state(&sdk, NULL, count));
  CHECK(api->on_init(&sdk));
  CHECK(api->on_restore_state(&sdk, bytes, count));
  const float before = host.pos.y;
  api->on_step(&sdk, 1.0f / 60.0f);
  if (platform)
    CHECK(host.pos.y > before + 0.1f);
  for (int i = 0; i < 300; ++i)
    api->on_step(&sdk, 1.0f / 60.0f);
  if (platform)
    CHECK(fabsf(host.pos.y + 1.25f) < 0.0001f);
  if (stationary || guide)
    CHECK(host.score == 1);
  CHECK(fabsf(host.pos.x) <= 7.0f && fabsf(host.pos.y) <= 4.0f);
  puts("STARTER_ABI_OK");
  return 0;
}
