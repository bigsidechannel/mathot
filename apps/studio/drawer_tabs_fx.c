#include "panels.h"
#include "vars_hud_panel.h"
#include "widgets.h"
#include <math.h>

typedef struct {
  float left, right, x, y, row_h, gap_x, gap_y;
} FlowRow;

static MtRect flow_next(FlowRow *f, float bw) {
  if (f->x > f->left + 0.5f && f->x + bw > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, bw, f->row_h);
  f->x += bw + f->gap_x;
  return r;
}

void drawer_lighting_browser(Studio *s, float rx, float ry, float rw,
                             float rh) {
  const StudioTheme *th = studio_theme_current();
  const StudioLightingState *st = &s->lighting;
  static const char *const kShaderNames[STUDIO_SHADER_COUNT] = {
      "None", "Vignette", "Sunset", "Night", "Sepia", "Noir", "Bloom", "CRT"};
  if (st->count <= 0)
    s->selected_light = -1;
  else if (s->selected_light < 0 || s->selected_light >= st->count)
    s->selected_light = 0;
  const StudioLight *sel =
      (s->selected_light >= 0 && s->selected_light < st->count)
          ? &st->lights[s->selected_light]
          : NULL;
  const bool editable = !s->app.playing;

  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = 21.0f,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_ui_button(s, flow_next(&flow, 66.0f), LIGHT_TOGGLE, 0, -1,
                      st->enabled ? "Light On" : "Light Off", st->enabled,
                      !editable, st->enabled ? BTN_PLAY : BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 62.0f), LIGHT_SHADOWS, 0, -1,
                      "Shadows", st->shadows_enabled, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_AMBIENT_DEC, 0, -1,
                      "Amb -", false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_AMBIENT_INC, 0, -1,
                      "Amb +", false, !editable, BTN_DEFAULT);
  char sh_lbl[28];
  SDL_snprintf(sh_lbl, sizeof(sh_lbl), "Shd:%s",
               kShaderNames[SDL_clamp((int)st->shader_preset, 0,
                                      (int)STUDIO_SHADER_COUNT - 1)]);
  studio_ui_ui_button(s, flow_next(&flow, 94.0f), SHADER_PRESET, 0, -1, sh_lbl,
                      st->shader_preset != STUDIO_SHADER_NONE, !editable,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), SHADER_GPU_FX, 0, -1,
                      "GPU FX", st->gpu_post_fx, !editable, BTN_DEFAULT);

  char amb_info[40];
  SDL_snprintf(amb_info, sizeof(amb_info), "Amb %d%% · %d %s",
               (int)lroundf(st->ambient * 100.0f), st->count,
               st->count == 1 ? "light" : "lights");
  if (flow.right - flow.x >= 96.0f)
    studio_ui_label(s, flow.x + 4.0f, flow.y + flow.row_h * 0.5f, 0,
                    th->text_secondary, amb_info, flow.right - flow.x - 4.0f);

  flow.x = flow.left;
  flow.y += flow.row_h + flow.gap_y;
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), LIGHT_ADD_POINT, 0, -1,
                      "+ Point", false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), LIGHT_ADD_DIR, 0, -1, "+ Sun",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(
      s, flow_next(&flow, 58.0f), LIGHT_BIND_NODE, 0, -1, "Bind Sel",
      sel && sel->node_id != 0,
      !editable || !sel || s->app.selected >= s->app.scene.count, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), LIGHT_COLOR, 0, -1, "Color",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), LIGHT_RAD_DEC, 0, -1, "R -",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), LIGHT_RAD_INC, 0, -1, "R +",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), LIGHT_INT_DEC, 0, -1, "I -",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), LIGHT_INT_INC, 0, -1, "I +",
                      false, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), LIGHT_CAST, 0, -1, "Cast",
                      sel && sel->cast_shadows, !editable || !sel, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 36.0f), LIGHT_DEL, 0, -1, "Del",
                      false, !editable || !sel, BTN_DEFAULT);

  const float cards_y = flow.y + flow.row_h + 6.0f;
  const float cards_h = fmaxf(32.0f, (ry + rh) - cards_y - 4.0f);
  if (st->count <= 0) {
    studio_ui_label(
        s, rx + 10.0f, cards_y + fminf(20.0f, cards_h * 0.5f), 0,
        th->text_muted,
        "Click + Point or + Sun to add a 2D light, then enable Light On.",
        fmaxf(80.0f, rw - 20.0f));
    return;
  }
  const float cw = 116.0f;
  const float cgap = 6.0f;
  const float ch = SDL_clamp(cards_h, 36.0f, 52.0f);
  const int max_cols = SDL_max(1, (int)((rw - 16.0f + cgap) / (cw + cgap)));
  for (int i = 0; i < st->count && i < max_cols; ++i) {
    const StudioLight *l = &st->lights[i];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)i * (cw + cgap), cards_y, cw, ch);
    const bool hov = studio_ui_hot(s, card, LIGHT_SELECT, i);
    const bool is_sel = (i == s->selected_light);
    studio_ui_rounded_framed(s, card, th->radius_card,
                             is_sel ? th->focus_tint
                             : hov  ? th->hover
                                    : th->surface,
                             is_sel ? th->focus : th->border);
    if (is_sel)
      studio_ui_left_accent_bar(s, card, th->focus);
    studio_ui_rounded_framed(
        s, studio_ui_area(card.x + 7.0f, card.y + 7.0f, 12.0f, 12.0f), 3.0f,
        l->color_hex, th->border);
    char l1[28], l2[32];
    SDL_snprintf(l1, sizeof(l1), "%s #%d%s",
                 l->kind == STUDIO_LIGHT_DIRECTIONAL ? "Sun" : "Point", i + 1,
                 l->node_id ? "*" : "");
    SDL_snprintf(l2, sizeof(l2), "R%.1f · I%.1f%s", (double)l->radius,
                 (double)l->intensity, l->cast_shadows ? " · Sh" : "");
    studio_ui_label_ui(s, card.x + 24.0f, card.y + 13.0f, 1, th->text_primary,
                       l1, cw - 30.0f);
    studio_ui_label_ui(s, card.x + 8.0f, card.y + ch - 11.0f, 0,
                       th->text_secondary, l2, cw - 16.0f);
  }
}

void drawer_particles_browser(Studio *s, float rx, float ry, float rw,
                              float rh) {
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;
  const bool has_em = s->particle_bank.emitter_count > 0;
  if (has_em && (s->selected_emitter < 0 ||
                 s->selected_emitter >= s->particle_bank.emitter_count))
    s->selected_emitter = 0;
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
  static const char *const kPresetBtns[STUDIO_PARTICLE_PRESET_COUNT] = {
      "+ Fire", "+ Smoke", "+ Sparks", "+ Rain", "+ Explode"};
  for (int p = 0; p < STUDIO_PARTICLE_PRESET_COUNT; ++p)
    studio_ui_ui_button(s, flow_next(&flow, p == 4 ? 72.0f : 62.0f),
                        PARTICLE_ADD_PRESET, p, -1, kPresetBtns[p], false,
                        !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), PARTICLE_BURST_ALL, 0, -1,
                      "Burst", false, !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 52.0f), PARTICLE_ATTACH, 0, -1,
                      "Attach", false, !editable || !has_em, BTN_DEFAULT);
  const bool sel_loop =
      has_em && s->particle_bank.emitters[s->selected_emitter].looping;
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), PARTICLE_TOGGLE_LOOP, 0, -1,
                      "Loop", sel_loop, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), PARTICLE_REMOVE, 0, -1, "Del",
                      false, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), PARTICLE_CLEAR, 0, -1,
                      "Clear", false, !editable || !has_em, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 56.0f), PARTICLE_PREVIEW_TOGGLE, 0,
                      -1, "Preview", s->particle_edit_preview, !has_em,
                      BTN_DEFAULT);
  if (has_em) {
    flow.x = flow.left;
    flow.y += flow.row_h + flow.gap_y;
    static const char *const kParamLbls[10] = {
        "Rate-", "Rate+", "Life-", "Life+", "Spd-",
        "Spd+",  "Grav-", "Grav+", "Size-", "Size+"};
    for (int k = 0; k < 10; ++k)
      studio_ui_ui_button(s, flow_next(&flow, 42.0f), PARTICLE_PARAM, k, -1,
                          kParamLbls[k], false, !editable, BTN_DEFAULT);
  }

  const float cards_y = flow.y + flow.row_h + 6.0f;
  const float cards_h = fmaxf(32.0f, (ry + rh) - cards_y - 4.0f);
  if (!has_em) {
    studio_ui_label(
        s, rx + 10.0f, cards_y + fminf(20.0f, cards_h * 0.5f), 0,
        th->text_muted,
        "Add a 2D particle emitter preset; click Burst to preview live.",
        fmaxf(80.0f, rw - 20.0f));
    return;
  }
  static const char *const kPresetNames[STUDIO_PARTICLE_PRESET_COUNT] = {
      "Fire", "Smoke", "Sparks", "Rain", "Explosion"};
  const float cw = 120.0f;
  const float cgap = 6.0f;
  const float ch = SDL_clamp(cards_h, 36.0f, 52.0f);
  const int max_cols = SDL_max(1, (int)((rw - 16.0f + cgap) / (cw + cgap)));
  for (int i = 0; i < s->particle_bank.emitter_count && i < max_cols; ++i) {
    const StudioParticleEmitter *em = &s->particle_bank.emitters[i];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)i * (cw + cgap), cards_y, cw, ch);
    const bool sel = (i == s->selected_emitter);
    const bool hov = studio_ui_hot(s, card, PARTICLE_SELECT, i);
    studio_ui_rounded_framed(s, card, th->radius_card,
                             sel ? th->focus_tint
                                 : (hov ? th->hover : th->surface),
                             sel ? th->focus : th->border);
    studio_ui_left_accent_bar(s, card, sel ? th->focus : th->border);
    const char *pname =
        (em->preset >= 0 && em->preset < STUDIO_PARTICLE_PRESET_COUNT)
            ? kPresetNames[em->preset]
            : "Emitter";
    char l1[32], l2[36];
    SDL_snprintf(l1, sizeof(l1), "%s #%d%s", pname, i + 1,
                 em->node_id ? "*" : "");
    SDL_snprintf(l2, sizeof(l2), "%.0f/s · %s", (double)em->rate,
                 em->looping ? "Loop" : "One");
    studio_ui_label_ui(s, card.x + 10.0f, card.y + 13.0f, 1, th->text_primary,
                       l1, cw - 16.0f);
    studio_ui_label_ui(s, card.x + 10.0f, card.y + ch - 11.0f, 0,
                       th->text_secondary, l2, cw - 16.0f);
  }
}

void drawer_systems_browser(Studio *s, float rx, float ry, float rw, float rh) {
  const StudioTheme *th = studio_theme_current();
  const bool editable = !s->app.playing;
  const int page = SDL_clamp(s->sys_page, 0, 7);
  s->sys_page = page;
  if (s->edit) {
    s->edit->vars_panel_drawn = false;
    s->edit->hud_panel_drawn = false;
  }

  /* Row 1: 8 compact 2D Workbench sub-tabs (keeping legacy indices 0..6
   * intact while placing Vars next to HUD for authoring workflow). */
  static const struct {
    const char *label;
    int page_id;
    float min_width;
  } kSysTabs[8] = {
      {"Input", 0, 48.0f}, {"Vars", 7, 44.0f},  {"HUD", 1, 44.0f},
      {"Audio", 2, 50.0f}, {"Cam", 3, 44.0f},   {"AI/Feel", 4, 58.0f},
      {"C23", 5, 40.0f},   {"Debug", 6, 52.0f},
  };
  FlowRow tabs = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = 20.0f,
                  .gap_x = 4.0f,
                  .gap_y = 2.0f};
  for (int t = 0; t < 8; ++t) {
    const float tw =
        fmaxf(kSysTabs[t].min_width,
              ceilf(studio_ui_text_width(s, 1, kSysTabs[t].label)) + 16.0f);
    studio_ui_ui_button(s, flow_next(&tabs, tw), SYS_PAGE, kSysTabs[t].page_id,
                        -1, kSysTabs[t].label, page == kSysTabs[t].page_id,
                        false, BTN_TAB);
  }

  const float sub_y = tabs.y + tabs.row_h + 2.0f;
  const float sub_h = fmaxf(36.0f, (ry + rh) - sub_y);
  if (page == 7) {
    studio_vars_panel_draw(s, rx, sub_y, rw, sub_h);
    return;
  }
  if (page == 1) {
    studio_hud_panel_draw(s, rx, sub_y, rw, sub_h);
    return;
  }

  /* Satır 2: Seçili sayfa kontrolleri. */
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = tabs.y + tabs.row_h + 6.0f,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
  char summary[192] = "";
  if (page == 0) {
    const int n_act = s->input_map.count < 9 ? s->input_map.count : 9;
    for (int a_i = 0; a_i < n_act; ++a_i) {
      const StudioInputAction *act = &s->input_map.items[a_i];
      const char *kname =
          act->key_primary ? SDL_GetScancodeName((SDL_Scancode)act->key_primary)
                           : "-";
      if (!kname || !kname[0])
        kname = "-";
      char lbl[24];
      SDL_snprintf(lbl, sizeof lbl, "%.5s:%.5s", act->name, kname);
      const float aw =
          fmaxf(72.0f, ceilf(studio_ui_text_width(s, 1, lbl)) + 16.0f);
      studio_ui_ui_button(s, flow_next(&flow, aw), SYS_INPUT_REBIND, a_i, -1,
                          lbl, s->rebind_action_idx == a_i, !editable,
                          BTN_DEFAULT);
    }
    studio_ui_ui_button(
        s,
        flow_next(
            &flow,
            fmaxf(48.0f, ceilf(studio_ui_text_width(s, 1, "+ Act")) + 16.0f)),
        SYS_INPUT_ADD, 0, -1, "+ Act", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(
        s,
        flow_next(&flow,
                  fmaxf(66.0f,
                        ceilf(studio_ui_text_width(s, 1, "Deadzone")) + 16.0f)),
        SYS_INPUT_DEADZONE, 0, -1, "Deadzone", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(
        s,
        flow_next(
            &flow,
            fmaxf(52.0f, ceilf(studio_ui_text_width(s, 1, "Reset")) + 16.0f)),
        SYS_INPUT_RESET, 0, -1, "Reset", false, !editable, BTN_DEFAULT);
    const float dz =
        s->input_map.count > 0 ? s->input_map.items[0].deadzone : 0.2f;
    SDL_snprintf(
        summary, sizeof summary,
        s->rebind_action_idx >= 0
            ? "Press a key to bind action (ESC cancels)..."
            : "Actions:%d%s  Deadzone:%.2f  Click action to rebind key.",
        s->input_map.count, s->gamepad ? " [Gamepad]" : "", (double)dz);
  } else if (page == 1) {
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_UI_PREVIEW, 0, -1,
                        "Preview", s->hud_edit_preview, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 0, -1, "+ Bar",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 1, -1, "+ Btn",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_UI_ADD, 3, -1, "+ Lbl",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_UI_SELECT, 0, -1,
                        "Next", false, s->game_ui.count <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_UI_ANCHOR, 0, -1,
                        "Anchor", false, !editable || s->game_ui.count <= 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_UI_BIND_SCORE, 0, -1,
                        "Bind Score", false, !editable || s->game_ui.count <= 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_UI_ADD, 2, -1, "Clear",
                        false, !editable || s->game_ui.count <= 0, BTN_DEFAULT);
    const bool is_tr = SDL_strcmp(s->game_ui.i18n.active_locale, "tr") == 0;
    studio_ui_ui_button(s, flow_next(&flow, 36.0f), SYS_UI_LOCALE, 0, -1,
                        is_tr ? "TR" : "EN", is_tr, !editable, BTN_DEFAULT);
    char ts_lbl[12];
    SDL_snprintf(
        ts_lbl, sizeof ts_lbl, "%.2gx",
        (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f));
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_UI_TEXT_SCALE, 0, -1,
                        ts_lbl, s->game_ui.text_scale > 1.05f, !editable,
                        BTN_DEFAULT);
    static const char *const kAspects[4] = {"Auto", "16:9", "4:3", "9:16"};
    const int asp = SDL_clamp(s->hud_preview_aspect, 0, 3);
    studio_ui_ui_button(s, flow_next(&flow, 46.0f), SYS_UI_ASPECT, 0, -1,
                        kAspects[asp], asp != 0, false, BTN_DEFAULT);
    if (s->game_ui.count > 0) {
      const int wi = SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1);
      const StudioUiWidget *uw = &s->game_ui.items[wi];
      SDL_snprintf(
          summary, sizeof summary, "HUD:%d  Lang:%s  Scale:%.2gx  Sel:%s (%s)",
          s->game_ui.count, is_tr ? "TR" : "EN",
          (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale : 1.0f),
          uw->name, studio_ui_anchor_name(uw->anchor));
    } else {
      SDL_snprintf(summary, sizeof summary,
                   "Lang:%s  Scale:%.2gx  Add + Bar, + Btn, or + Lbl.",
                   is_tr ? "TR" : "EN",
                   (double)(s->game_ui.text_scale > 0.1f ? s->game_ui.text_scale
                                                         : 1.0f));
    }
  } else if (page == 2) {
    static const char *const kCueNames[5] = {"Jump", "Hit", "Music", "Click",
                                             "Step"};
    const int sel_bus =
        SDL_clamp(s->selected_audio_bus, 0, STUDIO_BUS_COUNT - 1);
    const int cp = SDL_clamp(s->selected_audio_cue_preset, 0, 4);
    const int ci = studio_audio_mixer_find_cue(&s->audio_mixer, kCueNames[cp]);
    const bool cue_loop = ci >= 0 && s->audio_mixer.cues[ci].loop;
    char cue_lbl[20];
    SDL_snprintf(cue_lbl, sizeof cue_lbl, "Cue:%s", kCueNames[cp]);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_AUDIO_VOL_STEP, -1, -1,
                        "Vol-", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_AUDIO_VOL_STEP, 1, -1,
                        "Vol+", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 46.0f), SYS_AUDIO_MUTE, sel_bus, -1,
                        "Mute", s->audio_mixer.buses[sel_bus].muted, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_SOLO, sel_bus, -1,
                        "Solo", s->audio_mixer.buses[sel_bus].solo, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_FADE, sel_bus, -1,
                        "Fade", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_DUCK, 0, -1,
                        "Duck", s->audio_mixer.duck_music, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_AUDIO_CUE_PRESET, 0, -1,
                        cue_lbl, false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_BIND_CUE, 0, -1,
                        "Bind", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_AUDIO_CUE_LOOP, 0, -1,
                        "Loop", cue_loop, !editable || ci < 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_AUDIO_TEST, 0, -1,
                        "Test 2D", false, false, BTN_DEFAULT);
    SDL_snprintf(
        summary, sizeof summary,
        "Mst:%d%%  Mus:%d%%  SFX:%d%%  UI:%d%%  Cues:%d  Trig:%u%s",
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_MASTER].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_MUSIC].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_SFX].volume * 100.0f),
        (int)roundf(s->audio_mixer.buses[STUDIO_BUS_UI].volume * 100.0f),
        s->audio_mixer.cue_count, (unsigned)s->audio_mixer.cues_triggered,
        s->audio_mixer.duck_music ? "  Duck" : "");
  } else if (page == 3) {
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_CAM_TOGGLE, 0, -1,
                        "Follow", s->camera2d.follow_node_id != 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_CAM_TOGGLE, 1, -1,
                        "Pixel-Perf", s->camera2d.pixel_perfect, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_CAM_TOGGLE, 2, -1,
                        "Bounds", s->camera2d.use_bounds, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_CAM_DAMPING, 0, -1,
                        "Damping", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_CAM_TOGGLE, 3, -1,
                        "Shake", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SYS_CAM_TOGGLE, 4, -1,
                        "+ Parallax", s->camera2d.parallax_count > 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(
        s, flow_next(&flow, 58.0f), SYS_CAM_CLEAR_PARALLAX, 0, -1, "Clr Par",
        false, !editable || s->camera2d.parallax_count <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), SYS_CAM_DEADZONE, -1, -1,
                        "DZ -", false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), SYS_CAM_DEADZONE, 1, -1,
                        "DZ +", false, !editable, BTN_DEFAULT);
    SDL_snprintf(summary, sizeof summary,
                 "Cam:%s  Pixel:%s  Bounds:%s  Damp:%.1f  DZ:%.2f  Parallax:%d",
                 s->camera2d.follow_node_id ? "Follow" : "Free",
                 s->camera2d.pixel_perfect ? "ON" : "OFF",
                 s->camera2d.use_bounds ? "ON" : "OFF",
                 (double)s->camera2d.damping, (double)s->camera2d.deadzone.x,
                 s->camera2d.parallax_count);
  } else if (page == 4) {
    static const char *const kMatNames[4] = {"Default", "Ice", "Bouncy",
                                             "Sticky"};
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_FSM_ACTION, 0, -1,
                        "+ FSM", s->fsm_bank.count > 0, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_PHYS_MAT, 0, -1,
                        "Material", s->phys_material != STUDIO_PMAT_DEFAULT,
                        !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_NAV_TOGGLE, 0, -1,
                        "A* Nav", s->nav_active, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_SKEL_ADD, 0, -1,
                        "+ Bones", s->skeleton.count > 0, !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_SAVE_SLOT, 0, -1,
                        "Save F5", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), SYS_LOAD_SLOT, 0, -1,
                        "Load F6", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), SYS_AI_ADD, 0, -1, "+ AI",
                        s->ai_bank.count > 0, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_AI_MODE, 0, -1,
                        "AI Mode", s->ai_bank.count > 0,
                        !editable || s->ai_bank.count == 0, BTN_DEFAULT);
    const int mi = SDL_clamp((int)s->phys_material, 0, 3);
    SDL_snprintf(
        summary, sizeof summary,
        "FSM:%d  AI:%d  Mat:%s  A*:%s (len=%d)  Bones:%d  QuickSave:%s",
        s->fsm_bank.count, s->ai_bank.count, kMatNames[mi],
        s->nav_active ? "ON" : "OFF", s->nav_path_len, s->skeleton.count,
        s->quick_save_valid ? "ready" : "empty");
  } else if (page == 5) {
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_C23_INIT, 0, -1,
                        "Init C23", false, !s->has_project || !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 98.0f), SYS_C23_BUILD, 0, -1,
                        "Build & Reload", s->hot_module.loaded, !s->has_project,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_C23_UNLOAD, 0, -1,
                        "Unload", false, !s->hot_module.loaded, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 58.0f), SYS_VM_INIT, 0, -1,
                        "Init VM", false, !s->has_project || !editable,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_VM_RUN, 0, -1, "Run VM",
                        s->script_vm.loaded,
                        !s->script_vm.loaded && !s->has_project, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 54.0f), SYS_HOT_WATCH, 0, -1,
                        "Watch", s->hot_watch_enabled, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 72.0f), SCRIPT_OPEN, 0, -1,
                        "Script 2.0", s->script_open, false, BTN_DEFAULT);
    if (s->script_vm.last_error[0]) {
      SDL_snprintf(summary, sizeof summary, "C23 gen=%u  Watch:%s  VM err: %s",
                   (unsigned)s->hot_module.reload_generation,
                   s->hot_watch_enabled ? "ON" : "OFF",
                   s->script_vm.last_error);
    } else if (s->script_vm.loaded) {
      SDL_snprintf(summary, sizeof summary,
                   "C23 gen=%u  VM:%zu op (rel=%u top=%lld v7=%lld)  Watch:%s",
                   (unsigned)s->hot_module.reload_generation,
                   s->script_vm.length, (unsigned)s->script_vm.reload_count,
                   (long long)s->script_vm.last_result.top,
                   (long long)s->script_vm.last_result.vars[7],
                   s->hot_watch_enabled ? "ON" : "OFF");
    } else if (s->hot_module.loaded) {
      SDL_snprintf(summary, sizeof summary,
                   "C23 gen=%u  Watch:%s · Click Init VM for .mtvm.",
                   (unsigned)s->hot_module.reload_generation,
                   s->hot_watch_enabled ? "ON" : "OFF");
    } else {
      SDL_snprintf(summary, sizeof summary,
                   "SDK: mathot_sdk2d.h  Watch:%s · Init C23 or Init VM.",
                   s->hot_watch_enabled ? "ON" : "OFF");
    }
  } else {
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_PAUSE, 0, -1,
                        "Pause", s->live_debugger.paused, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_DBG_STEP, 1, -1,
                        "Step +1", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 62.0f), SYS_DBG_STEP, 10, -1,
                        "Step +10", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SYS_DBG_LAYER, 0, -1,
                        "Colliders", s->live_debugger.show_colliders, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_LAYER, 1, -1,
                        "Lights", s->live_debugger.show_lights, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 42.0f), SYS_DEBUG_TOGGLE, 0, -1,
                        "Nav", s->live_debugger.show_nav_grid, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_DEBUG_TOGGLE, 1, -1,
                        "Bounds", s->live_debugger.show_camera_bounds, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 52.0f), SYS_DBG_LAYER, 2, -1,
                        "Bones", s->live_debugger.show_skeleton, false,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 64.0f), SHELL_PANEL, 1, -1,
                        "Perf HUD", s->show_perf_hud, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 44.0f), SYS_REPLAY_REC, 0, -1,
                        "Rec", s->replay.recording, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 56.0f), SYS_REPLAY_PLAY, 0, -1,
                        "Replay", s->replay.playing_back,
                        s->replay.log.count == 0, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 68.0f), SYS_REPLAY_EXPORT, 0, -1,
                        "Exp Test", false, s->replay.log.count == 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 60.0f), LAYER_ADD, 0, -1, "+ Layer",
                        false, !editable, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 54.0f), NODE_LAYER_CYCLE, 0, -1,
                        "Layer>", false, !editable || s->layer_count == 0,
                        BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&flow, 40.0f), NODE_TAG_CYCLE, 0, -1,
                        "Tag", false, !editable, BTN_DEFAULT);
    if (s->has_project)
      studio_ui_ui_button(s, flow_next(&flow, 88.0f), EXPORT_GAME, 0, -1,
                          "Package .pak", false, !editable, BTN_DEFAULT);
    const StudioProfStats st = studio_debug_compute_stats(&s->live_debugger);
    SDL_snprintf(summary, sizeof summary,
                 "p50:%.1f p95:%.1f ms  Draws:%u  Mem:%uKB  Replay:%zu ev",
                 (double)st.p50_ms, (double)st.p95_ms, (unsigned)st.avg_draws,
                 (unsigned)st.last_mem_kb, s->replay.log.count);
  }

  float bottom_y = flow.y + flow.row_h;
  if (page == 2 && bottom_y + 30.0f <= ry + rh) {
    static const char *const kBusShort[STUDIO_BUS_COUNT] = {"Mst", "Mus", "SFX",
                                                            "UI"};
    const int sel_bus =
        SDL_clamp(s->selected_audio_bus, 0, STUDIO_BUS_COUNT - 1);
    const float strip_y = bottom_y + 5.0f;
    const float strip_h = 24.0f;
    const float gap = 4.0f;
    const float sw = fmaxf(52.0f, floorf((rw - 16.0f - gap * 3.0f) * 0.25f));
    for (int b = 0; b < STUDIO_BUS_COUNT; ++b) {
      const float bx = rx + 8.0f + (float)b * (sw + gap);
      const MtRect br = studio_ui_area(bx, strip_y, sw, strip_h);
      const bool bsel = b == sel_bus;
      const bool bhov = studio_ui_hot(s, br, SYS_AUDIO_SELECT_BUS, b);
      studio_ui_rounded_framed(s, br, th->radius_control,
                               bhov ? th->hover : th->surface,
                               bsel ? th->focus : th->border);
      const StudioAudioBus *bus = &s->audio_mixer.buses[b];
      const float fill_w =
          fmaxf(0.0f, (sw - 4.0f) * SDL_clamp(bus->volume, 0.0f, 1.0f));
      const uint32_t bar_col =
          bus->muted ? th->stop
          : bus->solo
              ? th->pause
              : (s->audio_mixer.bus_activity[b] > 0.05f ? th->play
                                                        : th->focus_tint);
      if (fill_w > 1.0f)
        studio_ui_rounded_box_alpha(
            s,
            studio_ui_area(bx + 2.0f, strip_y + 2.0f, fill_w, strip_h - 4.0f),
            2.0f, bar_col, bus->muted ? 0.45f : 0.78f);
      const float act_w =
          fmaxf(0.0f, (sw - 4.0f) * SDL_clamp(s->audio_mixer.bus_activity[b],
                                              0.0f, 1.0f));
      if (act_w > 1.0f)
        studio_ui_box_alpha(
            s, studio_ui_area(bx + 2.0f, strip_y + strip_h - 4.0f, act_w, 2.0f),
            th->play, 0.95f);
      char blbl[28];
      SDL_snprintf(blbl, sizeof blbl, "%s %d%%%s%s", kBusShort[b],
                   (int)roundf(bus->volume * 100.0f), bus->muted ? " M" : "",
                   bus->solo ? " S" : "");
      studio_ui_label_ui(s, bx + 6.0f, strip_y + strip_h * 0.5f, 0,
                         bsel ? th->text_primary : th->text_secondary, blbl,
                         fmaxf(20.0f, sw - 12.0f));
    }
    bottom_y = strip_y + strip_h;
  }
  const float info_y = bottom_y + 14.0f;
  const bool show_graph = page == 6 && rw >= 360.0f &&
                          (ry + rh) - (flow.y + flow.row_h) >= 34.0f &&
                          s->live_debugger.count > 0;
  const float label_w =
      show_graph ? fmaxf(80.0f, rw - 160.0f) : fmaxf(80.0f, rw - 20.0f);
  if (info_y + 10.0f <= ry + rh)
    studio_ui_label(s, rx + 10.0f, info_y, 0, th->text_secondary, summary,
                    label_w);
  if (show_graph) {
    const float gx = rx + rw - 140.0f;
    const float gy = fminf(ry + rh - 28.0f, flow.y + flow.row_h + 6.0f);
    const float gw = 128.0f;
    const float gh = 22.0f;
    studio_ui_rounded_framed(s, studio_ui_area(gx, gy, gw, gh),
                             th->radius_control, th->background, th->border);
    const int n = s->live_debugger.count < 32 ? s->live_debugger.count : 32;
    const int start =
        (s->live_debugger.head - n + STUDIO_PROF_HISTORY) % STUDIO_PROF_HISTORY;
    for (int bi = 0; bi < n; ++bi) {
      const int idx = (start + bi) % STUDIO_PROF_HISTORY;
      const float ms = s->live_debugger.samples[idx].frame_ms;
      const float frac = SDL_clamp(ms / 33.3f, 0.08f, 1.0f);
      const float bh = (gh - 4.0f) * frac;
      studio_ui_box(s,
                    studio_ui_area(gx + 2.0f + (float)bi * 3.8f,
                                   gy + gh - 2.0f - bh, 2.8f, bh),
                    ms > 16.7f ? th->pause : th->focus);
    }
  }
}
