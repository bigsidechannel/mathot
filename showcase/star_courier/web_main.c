#include "game.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <stdio.h>

static ScGame g_game;
static ScInput g_input;
static MtSoft2D *g_fb;

/* clang-format off */
EM_JS(void, sc_js_present_rgba, (const uint8_t *ptr, int w, int h), {
  var c = document.getElementById('canvas');
  if (!c)
    return;
  var ctx = c.getContext('2d');
  var bytes = HEAPU8.subarray(ptr, ptr + w * h * 4);
  var img = new ImageData(new Uint8ClampedArray(bytes), w, h);
  ctx.putImageData(img, 0, 0);
});

EM_JS(void, sc_js_beep, (float freq, float dur, float pan), {
  try {
    window._scAudio = window._scAudio || new (window.AudioContext || window.webkitAudioContext)();
    var ac = window._scAudio;
    var osc = ac.createOscillator();
    var gain = ac.createGain();
    osc.type = 'triangle';
    osc.frequency.value = freq;
    gain.gain.setValueAtTime(0.12, ac.currentTime);
    gain.gain.exponentialRampToValueAtTime(0.001, ac.currentTime + dur);
    osc.connect(gain);
    gain.connect(ac.destination);
    osc.start();
    osc.stop(ac.currentTime + dur);
  } catch (e) {}
});
/* clang-format on */

static EM_BOOL on_key(int event_type, const EmscriptenKeyboardEvent *e,
                      void *user) {
  (void)user;
  const bool down = (event_type == EMSCRIPTEN_EVENT_KEYDOWN);
  if (!e)
    return EM_FALSE;
  if (e->keyCode == 37 || e->keyCode == 65)
    g_input.left = down;
  else if (e->keyCode == 39 || e->keyCode == 68)
    g_input.right = down;
  else if (e->keyCode == 32 || e->keyCode == 38 || e->keyCode == 87)
    g_input.jump = down;
  else if (e->keyCode == 16 || e->keyCode == 75)
    g_input.dash = down;
  else if (e->keyCode == 13)
    g_input.start_or_confirm = down;
  else if (e->keyCode == 80)
    g_input.pause_toggle = down;
  else if (e->keyCode == 76)
    g_input.lang_toggle = down;
  else if (e->keyCode == 82)
    g_input.restart = down;
  return EM_TRUE;
}

static void frame_loop(void) {
  sc_game_step(&g_game, g_input, 1.0f / 60.0f);

  if (g_game.last_sfx == SC_SFX_JUMP)
    sc_js_beep(340.0f, 0.08f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_DASH)
    sc_js_beep(520.0f, 0.07f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_CORE)
    sc_js_beep(660.0f, 0.12f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_PORTAL)
    sc_js_beep(880.0f, 0.18f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_HIT)
    sc_js_beep(140.0f, 0.18f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_VICTORY)
    sc_js_beep(1040.0f, 0.30f, 0.0f);

  sc_game_render(&g_game, g_fb);
  sc_js_present_rgba(mt_soft2d_pixels(g_fb), (int)mt_soft2d_width(g_fb),
                     (int)mt_soft2d_height(g_fb));
}

int main(void) {
  if (!sc_game_init(&g_game))
    return 1;
  if (mt_soft2d_create(960, 540, &g_fb) != MT_SUCCESS)
    return 2;
  emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE,
                                  on_key);
  emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE,
                                on_key);
  emscripten_set_main_loop(frame_loop, 60, 1);
  return 0;
}
