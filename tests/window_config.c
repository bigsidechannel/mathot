/** @file window_config.c
 * @brief GPU/Vulkan verification for D19.2 MtWindowConfig options (fullscreen,
 * VSync modes, HiDPI, minimum size, window icon) and negative error paths.
 */
#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <stdio.h>
#include <string.h>

static bool surface_has_mode(VkPresentModeKHR wanted,
                             const VkPresentModeKHR *modes, uint32_t count) {
  for (uint32_t i = 0; i < count; ++i) {
    if (modes[i] == wanted)
      return true;
  }
  return false;
}

static void fill_icon(uint8_t *pixels, unsigned side) {
  for (unsigned y = 0; y < side; ++y) {
    for (unsigned x = 0; x < side; ++x) {
      const size_t i = ((size_t)y * side + x) * 4U;
      pixels[i + 0] = (uint8_t)(x * 16U);
      pixels[i + 1] = (uint8_t)(y * 16U);
      pixels[i + 2] = 220U;
      pixels[i + 3] = 255U;
    }
  }
}

int main(void) {
  /* 1. Zero-initialized legacy config must keep defaults and render cleanly. */
  MtWindow *w = nullptr;
  MtRenderer *r = nullptr;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot | D19.2 legacy",
                                          .width = 320,
                                          .height = 240},
                         &w) == MT_SUCCESS);
  CHECK(w != nullptr);
  CHECK(!mt_window_fullscreen(w));
  CHECK(!mt_window_high_dpi(w));
  CHECK(mt_window_vsync(w) == MT_VSYNC_DEFAULT);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0.1f, 0.2f, 0.3f, 1.0f}) ==
        MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).frames == 1);

  /* Query supported surface present modes to test both supported and
   * unsupported VSync modes accurately without guessing driver capabilities. */
  uint32_t mode_count = 0;
  CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
            r->physical, r->surface, &mode_count, nullptr) == VK_SUCCESS);
  CHECK(mode_count > 0);
  VkPresentModeKHR *modes = calloc(mode_count, sizeof(*modes));
  CHECK(modes != nullptr);
  CHECK(vkGetPhysicalDeviceSurfacePresentModesKHR(
            r->physical, r->surface, &mode_count, modes) == VK_SUCCESS);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  r = nullptr;
  w = nullptr;

  /* 2. HiDPI + min_width/min_height + RGBA8 icon + text input toggle. */
  enum { ICON_SIDE = 16 };
  uint8_t icon_rgba[ICON_SIDE * ICON_SIDE * 4];
  fill_icon(icon_rgba, ICON_SIDE);
  const MtWindowConfig rich = {
      .title = "mathot | D19.2 rich",
      .width = 400,
      .height = 300,
      .vsync = MT_VSYNC_ON,
      .high_dpi = true,
      .min_width = 240,
      .min_height = 180,
      .icon = {.width = ICON_SIDE, .height = ICON_SIDE, .rgba = icon_rgba}};
  CHECK(mt_window_create(rich, &w) == MT_SUCCESS);
  CHECK(mt_window_high_dpi(w));
  CHECK(!mt_window_fullscreen(w));
  CHECK(mt_window_vsync(w) == MT_VSYNC_ON);
  int min_w = 0;
  int min_h = 0;
  CHECK(SDL_GetWindowMinimumSize(w->handle, &min_w, &min_h));
  CHECK(min_w == 240 && min_h == 180);
  CHECK(mt_window_resize(w, 200, 180) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_resize(w, 240, 120) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_resize(w, 360, 260) == MT_SUCCESS);
  CHECK(mt_window_set_text_input(w, true) == MT_SUCCESS);
  CHECK(mt_window_text_input_active(w));
  CHECK(mt_window_set_text_input(w, false) == MT_SUCCESS);
  CHECK(!mt_window_text_input_active(w));
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0.2f, 0.4f, 0.1f, 1.0f}) ==
        MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).frames == 1);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  r = nullptr;
  w = nullptr;

  /* 3. Fullscreen window option (supported or clean MT_ERROR_UNSUPPORTED). */
  const MtResult fs_res =
      mt_window_create((MtWindowConfig){.title = "mathot | D19.2 fullscreen",
                                        .width = 320,
                                        .height = 240,
                                        .fullscreen = true},
                       &w);
  int fs_supported = 0;
  if (fs_res == MT_SUCCESS) {
    fs_supported = 1;
    CHECK(w != nullptr);
    CHECK(mt_window_fullscreen(w));
    CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
    CHECK(mt_renderer_present(r, (MtColor){0.05f, 0.05f, 0.15f, 1.0f}) ==
          MT_SUCCESS);
    CHECK(mt_renderer_wait(r) == MT_SUCCESS);
    mt_renderer_destroy(r);
    mt_window_destroy(w);
    r = nullptr;
    w = nullptr;
  } else {
    CHECK(fs_res == MT_ERROR_UNSUPPORTED);
    CHECK(w == nullptr);
  }

  /* 4. VSync modes: every supported mode renders; unsupported returns
   * MT_ERROR_UNSUPPORTED with zero leaked resources. */
  static const struct {
    MtVsyncMode mode;
    VkPresentModeKHR vk;
  } vsync_cases[] = {
      {MT_VSYNC_ON, VK_PRESENT_MODE_FIFO_KHR},
      {MT_VSYNC_OFF, VK_PRESENT_MODE_IMMEDIATE_KHR},
      {MT_VSYNC_MAILBOX, VK_PRESENT_MODE_MAILBOX_KHR},
      {MT_VSYNC_ADAPTIVE, VK_PRESENT_MODE_FIFO_RELAXED_KHR},
  };
  unsigned vsync_supported_count = 0;
  unsigned vsync_unsupported_count = 0;
  for (size_t i = 0; i < sizeof(vsync_cases) / sizeof(vsync_cases[0]); ++i) {
    const bool expected_ok =
        surface_has_mode(vsync_cases[i].vk, modes, mode_count);
    CHECK(mt_window_create((MtWindowConfig){.title = "mathot | D19.2 vsync",
                                            .width = 320,
                                            .height = 240,
                                            .vsync = vsync_cases[i].mode},
                           &w) == MT_SUCCESS);
    CHECK(mt_window_vsync(w) == vsync_cases[i].mode);
    const MtResult rr = mt_renderer_create(w, &r);
    if (expected_ok) {
      CHECK(rr == MT_SUCCESS && r != nullptr);
      CHECK(mt_renderer_present(r, (MtColor){0.1f, 0.1f, 0.1f, 1.0f}) ==
            MT_SUCCESS);
      CHECK(mt_renderer_wait(r) == MT_SUCCESS);
      mt_renderer_destroy(r);
      r = nullptr;
      ++vsync_supported_count;
    } else {
      CHECK(rr == MT_ERROR_UNSUPPORTED && r == nullptr);
      ++vsync_unsupported_count;
    }
    mt_window_destroy(w);
    w = nullptr;
  }

  /* 4b. Deterministic unsupported VSync rejection on a FIFO-only surface. */
  const VkPresentModeKHR fifo_only[] = {VK_PRESENT_MODE_FIFO_KHR};
  VkPresentModeKHR chosen = VK_PRESENT_MODE_MAX_ENUM_KHR;
  CHECK(mt_vk_select_present_mode_from_list(MT_VSYNC_DEFAULT, fifo_only, 1,
                                            &chosen) == MT_SUCCESS &&
        chosen == VK_PRESENT_MODE_FIFO_KHR);
  CHECK(mt_vk_select_present_mode_from_list(MT_VSYNC_ON, fifo_only, 1,
                                            &chosen) == MT_SUCCESS &&
        chosen == VK_PRESENT_MODE_FIFO_KHR);
  chosen = VK_PRESENT_MODE_MAX_ENUM_KHR;
  CHECK(mt_vk_select_present_mode_from_list(MT_VSYNC_OFF, fifo_only, 1,
                                            &chosen) == MT_ERROR_UNSUPPORTED &&
        chosen == VK_PRESENT_MODE_MAX_ENUM_KHR);
  CHECK(mt_vk_select_present_mode_from_list(MT_VSYNC_MAILBOX, fifo_only, 1,
                                            &chosen) == MT_ERROR_UNSUPPORTED &&
        chosen == VK_PRESENT_MODE_MAX_ENUM_KHR);
  CHECK(mt_vk_select_present_mode_from_list(MT_VSYNC_ADAPTIVE, fifo_only, 1,
                                            &chosen) == MT_ERROR_UNSUPPORTED &&
        chosen == VK_PRESENT_MODE_MAX_ENUM_KHR);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_vk_select_present_mode_from_list((MtVsyncMode)77, fifo_only, 1,
                                            &chosen) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* 5. Negative config paths on live display must fail cleanly without leak. */
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad", .width = 320, .height = 240, .min_width = 500},
            &w) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(w == nullptr);
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad_icon",
                .width = 320,
                .height = 240,
                .icon = {.width = 16, .height = 16, .rgba = nullptr}},
            &w) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(w == nullptr);
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad_vsync",
                .width = 320,
                .height = 240,
                // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
                .vsync = (MtVsyncMode)42},
            &w) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(w == nullptr);

  free(modes);
  printf("WINDOW_CONFIG_D192_OK fs=%d vsync_ok=%u vsync_unsupported=%u "
         "icon=1 hidpi=1 min_size=1\n",
         fs_supported, vsync_supported_count, vsync_unsupported_count);
  return 0;
}
