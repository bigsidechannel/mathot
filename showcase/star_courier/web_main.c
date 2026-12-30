#include "game.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <stdio.h>

static ScGame g_game;
static ScInput g_input;

/* clang-format off */
EM_JS(void, sc_js_clear, (int w, int h), {
  var c = document.getElementById('canvas');
  if (!c)
    return;
  var ctx = c.getContext('2d');
  ctx.fillStyle = '#0b1020';
  ctx.fillRect(0, 0, w, h);
});

EM_JS(void, sc_js_rect, (float x, float y, float w, float h, const char *col), {
  var c = document.getElementById('canvas');
  if (!c)
    return;
  var ctx = c.getContext('2d');
  ctx.fillStyle = UTF8ToString(col);
  ctx.fillRect(x, y, w, h);
});

EM_JS(void, sc_js_text,
      (float x, float y, int px, const char *col, const char *txt), {
        var c = document.getElementById('canvas');
        if (!c)
          return;
        var ctx = c.getContext('2d');
        ctx.fillStyle = UTF8ToString(col);
        ctx.font = 'bold ' + px + 'px monospace';
        ctx.fillText(UTF8ToString(txt), x, y);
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
}
catch(e) {}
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
  else if (g_game.last_sfx == SC_SFX_CORE)
    sc_js_beep(660.0f, 0.12f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_PORTAL)
    sc_js_beep(880.0f, 0.18f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_HIT)
    sc_js_beep(140.0f, 0.18f, 0.0f);
  else if (g_game.last_sfx == SC_SFX_VICTORY)
    sc_js_beep(1040.0f, 0.30f, 0.0f);

  const float ts = 45.0f;
  const float ox = 30.0f;
  const float oy = 0.0f;
  sc_js_clear(960, 540);

  for (uint32_t r = 0; r < SC_ROWS; ++r) {
    for (uint32_t c = 0; c < SC_COLS; ++c) {
      if (g_game.tiles[r * SC_COLS + c] == 1U) {
        sc_js_rect(ox + (float)c * ts, oy + (float)r * ts, ts - 1.0f, ts - 1.0f,
                   "#26334d");
      }
    }
  }

  /* Portal */
  sc_js_rect(ox + (g_game.portal_pos.x - 0.4f) * ts,
             oy + (g_game.portal_pos.y - 0.5f) * ts, 0.8f * ts, 1.0f * ts,
             g_game.portal_open ? "#2dd4bf" : "#475569");

  /* Energy cores */
  for (int i = 0; i < g_game.core_count; ++i) {
    if (g_game.cores[i].collected)
      continue;
    sc_js_rect(ox + (g_game.cores[i].pos.x - 0.25f) * ts,
               oy + (g_game.cores[i].pos.y - 0.25f) * ts, 0.5f * ts, 0.5f * ts,
               "#facc15");
  }

  /* Drones */
  for (int i = 0; i < g_game.drone_count; ++i) {
    sc_js_rect(ox + (g_game.drones[i].pos.x - 0.35f) * ts,
               oy + (g_game.drones[i].pos.y - 0.35f) * ts, 0.7f * ts, 0.7f * ts,
               "#f43f5e");
  }

  /* Player */
  sc_js_rect(ox + (g_game.player_pos.x - 0.34f) * ts,
             oy + (g_game.player_pos.y - 0.44f) * ts, 0.68f * ts, 0.88f * ts,
             "#38bdf8");

  char hud[128];
  snprintf(hud, sizeof hud, "%s  |  SCORE: %d  |  LIVES: %d  |  CORES: %d/%d",
           sc_game_text(&g_game, g_game.level == 0 ? "sector1" : "sector2"),
           g_game.score, g_game.lives, g_game.cores_collected,
           g_game.core_count);
  sc_js_text(38.0f, 30.0f, 16, "#e2e8f0", hud);

  if (g_game.state == SC_STATE_TITLE) {
    sc_js_text(320.0f, 240.0f, 36, "#38bdf8", sc_game_text(&g_game, "title"));
    sc_js_text(250.0f, 290.0f, 18, "#facc15", sc_game_text(&g_game, "prompt"));
  } else if (g_game.state == SC_STATE_PAUSED) {
    sc_js_text(390.0f, 260.0f, 32, "#f8fafc", sc_game_text(&g_game, "paused"));
  } else if (g_game.state == SC_STATE_VICTORY) {
    sc_js_text(290.0f, 250.0f, 32, "#2dd4bf", sc_game_text(&g_game, "victory"));
  } else if (g_game.state == SC_STATE_GAME_OVER) {
    sc_js_text(340.0f, 250.0f, 32, "#f43f5e",
               sc_game_text(&g_game, "gameover"));
  }
}

int main(void) {
  if (!sc_game_init(&g_game))
    return 1;
  emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE,
                                  on_key);
  emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_TRUE,
                                on_key);
  emscripten_set_main_loop(frame_loop, 60, 1);
  return 0;
}
