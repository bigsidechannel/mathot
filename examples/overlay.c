#include "overlay.h"
#ifdef MATHOT_HAS_DEBUG
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>
#include <string.h>

// Oyun eylemleri fiziksel tuşla, konsol harfleri etkin düzene göre okunur.
static char key_letter(uint32_t key) {
  SDL_Keycode code =
      SDL_GetKeyFromScancode((SDL_Scancode)key, SDL_KMOD_NONE, false);
  if (code == 0x0131 || code == 0x0130)
    return 'i';
  if (code >= 'A' && code <= 'Z')
    code += 'a' - 'A';
  if ((code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') ||
      code == ' ' || code == '-' || code == '_')
    return (char)code;
  return 0;
}

bool overlay_key(Overlay *overlay, uint32_t key) {
  if (key == SDL_SCANCODE_F1) {
    overlay->editing = !overlay->editing;
    return true;
  }
  if (!overlay->editing)
    return false;
  size_t length = strlen(overlay->input);
  if (key == SDL_SCANCODE_ESCAPE) {
    overlay->editing = false;
    overlay->input[0] = 0;
  } else if (key == SDL_SCANCODE_RETURN) {
    if (length)
      mt_console_command(overlay->console, overlay->input);
    overlay->input[0] = 0;
  } else if (key == SDL_SCANCODE_BACKSPACE) {
    if (length)
      overlay->input[length - 1] = 0;
  } else if (length + 1 < sizeof(overlay->input)) {
    overlay->input[length] = key_letter(key);
    overlay->input[length + 1] = 0;
  }
  return true;
}

bool overlay_draw(const Overlay *overlay, Canvas canvas) {
  const MtConsole *c = overlay->console;
  const MtColor bg = {0.003f, 0.006f, 0.019f, 0.94f};
  const MtColor accent = {0.33f, 1, 0.85f, 1};
  const MtColor text = {0.83f, 0.89f, 1, 1};
  const MtFrameStats stats = mt_renderer_stats(canvas.renderer);
  float width = stats.width ? (float)stats.width : 960;
  if (mt_console_fps_visible(c)) {
    MtMetrics m = mt_console_metrics(c);
    char line[96];
    SDL_snprintf(line, sizeof(line), "%.0f FPS   %.2f MS   %u DRAWS", m.fps,
                 m.milliseconds, m.draw_calls);
    float x = width > 640 ? width - 410 : 12;
    float y = width > 640 ? 26 : 122;
    if (mt_ui_panel(canvas.renderer, canvas.pixel, (MtRect){x, y, 382, 40},
                    bg) != MT_SUCCESS ||
        !label(canvas, (MtVec2){x + 12, y + 13}, 2, line, accent))
      return false;
  }
  bool log = mt_console_log_visible(c);
  if (!overlay->editing && !log)
    return true;
  float scale = width >= 820 ? 2 : 1;
  float y = width >= 820 ? 150 : 174;
  float row = scale * 7 + 11;
  unsigned lines = log ? 4u : 1u;
  if (mt_ui_panel(
          canvas.renderer, canvas.pixel,
          (MtRect){28, y - 16, width > 56 ? width - 56 : 1,
                   row * (float)(lines + (overlay->editing ? 2u : 0u)) + 20},
          bg) != MT_SUCCESS)
    return false;
  if (overlay->editing) {
    if (!label(canvas, (MtVec2){44, y}, scale,
               "F1   /   FPS    LOG    SCENE DUSK    SCENE NIGHT    RELOAD",
               accent))
      return false;
    y += row;
    char prompt[80];
    SDL_snprintf(prompt, sizeof(prompt), "> %s_", overlay->input);
    if (!label(canvas, (MtVec2){44, y}, scale, prompt, text))
      return false;
    y += row;
  }
  for (unsigned i = 0; i < lines; ++i) {
    const char *line = mt_console_line(c, i);
    if (!line)
      break;
    if (!label(canvas, (MtVec2){44, y}, scale, line, i ? text : accent))
      return false;
    y += row;
  }
  return true;
}
#endif
