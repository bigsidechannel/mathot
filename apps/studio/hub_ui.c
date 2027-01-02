#include "editor_internal.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *const kHubCategories[] = {
    "All", "Core", "Action", "Strategy", "RPG & Story", "Arcade",
};

static const char *const kHubCatLabels[] = {
    "All", "Core", "Action", "Strategy", "RPG", "Arcade",
};

enum {
  HUB_CAT_COUNT = (int)(sizeof(kHubCategories) / sizeof(kHubCategories[0])),
  HUB_TEMPLATES_PER_PAGE = 6,
  HUB_RECENT_SIDE_MAX = 4,
  HUB_RECENT_TAB_MAX = 8,
};

typedef struct {
  const char *dir_name;
  const char *title;
  const char *genre;
  const char *summary;
  uint32_t accent_rgb;
} HubShowcaseSpec;

static const HubShowcaseSpec kShowcases[3] = {
    {
        .dir_name = "star_courier",
        .title = "Star Courier",
        .genre = "Top-Down Action + WASM",
        .summary = "Fast delivery loop with enemies, soft2d and web export.",
        .accent_rgb = 0x2D7FF9U,
    },
    {
        .dir_name = "sky_jumper",
        .title = "Sky Jumper",
        .genre = "2D Platformer",
        .summary = "Swept CCD, one-way ledges, coyote time and jump buffer.",
        .accent_rgb = 0x2EA043U,
    },
    {
        .dir_name = "nova_swarm",
        .title = "Nova Swarm",
        .genre = "Bullet-Hell Arena",
        .summary = "Spatial hash broad-phase, steering waves and particles.",
        .accent_rgb = 0xEC4899U,
    },
};

static bool hub_template_matches_cat(const MtHubTemplateInfo *info, int cat) {
  if (info == NULL)
    return false;
  if (cat <= 0 || cat >= HUB_CAT_COUNT)
    return true;
  return SDL_strcmp(info->category, kHubCategories[cat]) == 0;
}

static size_t hub_count_filtered(int cat) {
  const size_t total = mt_editor_hub_template_count();
  size_t count = 0U;
  for (size_t i = 0U; i < total; ++i) {
    if (hub_template_matches_cat(mt_editor_hub_template_at(i), cat))
      ++count;
  }
  return count;
}

typedef struct {
  int cat;
  size_t start;
  int *out_idx;
  size_t max_out;
} HubPageQuery;

static size_t hub_collect_page(HubPageQuery query) {
  const size_t total = mt_editor_hub_template_count();
  size_t seen = 0U;
  size_t out = 0U;
  for (size_t i = 0U; i < total && out < query.max_out; ++i) {
    if (!hub_template_matches_cat(mt_editor_hub_template_at(i), query.cat))
      continue;
    if (seen >= query.start)
      query.out_idx[out++] = (int)i;
    ++seen;
  }
  return out;
}

static int hub_first_filtered(int cat) {
  const size_t total = mt_editor_hub_template_count();
  for (size_t i = 0U; i < total; ++i) {
    if (hub_template_matches_cat(mt_editor_hub_template_at(i), cat))
      return (int)i;
  }
  return -1;
}

static void hub_editor_data_path(char *out_buf, size_t cap) {
  out_buf[0] = '\0';
  const char *base = SDL_GetBasePath();
  if (base == NULL || base[0] == '\0')
    return;
  if (SDL_snprintf(out_buf, cap, "%seditor-data", base) >= (int)cap)
    out_buf[0] = '\0';
}

static bool hub_dir_exists(const char *path) {
  SDL_PathInfo info = {0};
  return path != NULL && path[0] != '\0' && SDL_GetPathInfo(path, &info) &&
         info.type == SDL_PATHTYPE_DIRECTORY;
}

static void hub_find_showcase_root(Studio *s) {
  if (s->edit->hub_showcase_root[0] != '\0' &&
      hub_dir_exists(s->edit->hub_showcase_root))
    return;
  const char *candidates[3] = {"showcase", "../showcase", NULL};
  char base_buf[1024] = {0};
  const char *base = SDL_GetBasePath();
  if (base != NULL && base[0] != '\0' &&
      SDL_snprintf(base_buf, sizeof(base_buf), "%s../showcase", base) <
          (int)sizeof(base_buf)) {
    candidates[2] = base_buf;
  }
  for (size_t i = 0; i < 3; ++i) {
    if (candidates[i] != NULL && hub_dir_exists(candidates[i])) {
      SDL_strlcpy(s->edit->hub_showcase_root, candidates[i],
                  sizeof(s->edit->hub_showcase_root));
      return;
    }
  }
}

void studio_parse_startup_cli(int argc, char *const *argv,
                              StudioStartupCli *out) {
  if (out == NULL)
    return;
  *out = (StudioStartupCli){0};
  if (argc <= 1 || argv == NULL) {
    out->hub_open = true;
    out->interactive = true;
    return;
  }
  const bool hub_cli = argc == 2 && SDL_strcmp(argv[1], "--hub") == 0;
  const bool compact_cli = argc == 2 && SDL_strcmp(argv[1], "--compact") == 0;
  const bool script_cli =
      argc == 2 && SDL_strcmp(argv[1], "--script-editor") == 0;
  const bool new_proj_cli = (argc == 3 || argc == 4) &&
                            SDL_strcmp(argv[1], "--new-project") == 0 &&
                            argv[2] != NULL && argv[2][0] != '\0';
  const bool flag_proj_cli = argc == 3 &&
                             SDL_strcmp(argv[1], "--project") == 0 &&
                             argv[2] != NULL && argv[2][0] != '\0';
  const bool direct_proj_cli =
      argc == 2 && argv[1] != NULL && argv[1][0] != '\0' && argv[1][0] != '-';
  out->hub_open = hub_cli || compact_cli;
  out->compact = compact_cli;
  out->script_cli = script_cli;
  out->new_proj_cli = new_proj_cli;
  out->open_proj_cli = flag_proj_cli || direct_proj_cli;
  if (new_proj_cli) {
    out->project_path = argv[2];
    out->project_name = argc == 4 ? argv[3] : NULL;
  } else if (flag_proj_cli) {
    out->project_path = argv[2];
  } else if (direct_proj_cli) {
    out->project_path = argv[1];
  }
  out->interactive = hub_cli || compact_cli || script_cli || new_proj_cli ||
                     out->open_proj_cli;
}

void studio_hub_init(Studio *s) {
  if (!s || !s->edit)
    return;
  s->edit->hub_selected_template = 0;
  s->edit->hub_tab = 0;
  s->edit->hub_cat_filter = 0;
  s->edit->hub_scroll = 0;
  s->edit->hub_drawn = false;
  s->edit->hub_warning_badge_drawn = false;
  s->edit->hub_status_error = false;
  hub_find_showcase_root(s);
  if (s->hub_open && s->edit->hub_recent_path[0] == '\0') {
    char *pref = SDL_GetPrefPath("mathot", "studio");
    if (pref != NULL) {
      if (SDL_snprintf(s->edit->hub_recent_path,
                       sizeof(s->edit->hub_recent_path), "%shub_recent.txt",
                       pref) >= (int)sizeof(s->edit->hub_recent_path)) {
        s->edit->hub_recent_path[0] = '\0';
      }
      SDL_free(pref);
    }
  }
  if (s->edit->hub_recent_path[0] != '\0') {
    MtHubRecentList loaded = {0};
    if (mt_editor_hub_recent_load(s->edit->hub_recent_path, &loaded) ==
        MT_SUCCESS) {
      s->edit->hub_recent = loaded;
    }
  }
}

bool studio_hub_can_close(const Studio *s) {
  return s && (s->has_project || s->sample_scene_loaded);
}

void studio_hub_open(Studio *s) {
  if (!s || !s->edit || s->app.playing)
    return;
  s->shell_menu = 0;
  s->palette_open = false;
  s->hub_open = true;
  s->edit->hub_status_error = false;
  if (s->edit->hub_recent_path[0] != '\0') {
    MtHubRecentList loaded = {0};
    if (mt_editor_hub_recent_load(s->edit->hub_recent_path, &loaded) ==
        MT_SUCCESS) {
      s->edit->hub_recent = loaded;
    }
  }
  studio_status(
      s, studio_hub_can_close(s)
             ? "Project Hub open. Press Esc to return to workspace."
             : "Project Hub open. Create or open a project, or load Sample "
               "Scene.");
}

void studio_hub_close(Studio *s) {
  if (!s)
    return;
  if (!studio_hub_can_close(s)) {
    studio_status(s, "Select a project, template, or Load Sample Scene.");
    return;
  }
  s->hub_open = false;
  studio_status(s, "Returned to workspace.");
}

void studio_hub_record_recent(Studio *s) {
  if (!s || !s->edit || !s->has_project || s->project_dir[0] == '\0')
    return;
  if (s->edit->hub_recent_path[0] == '\0')
    return;
  const uint64_t now_sec = (uint64_t)time(NULL);
  if (mt_editor_hub_recent_record(&s->edit->hub_recent, s->project_dir,
                                  now_sec) == MT_SUCCESS) {
    (void)mt_editor_hub_recent_save(s->edit->hub_recent_path,
                                    &s->edit->hub_recent);
  }
}

static void hub_format_warnings(uint32_t flags, char *out_buf, size_t cap) {
  out_buf[0] = '\0';
  if (flags == MT_HUB_HEALTH_OK)
    return;
  const char *parts[6] = {NULL};
  size_t n = 0;
  if ((flags & MT_HUB_WARN_MISSING_PROJECT) != 0U)
    parts[n++] = "Missing";
  if ((flags & MT_HUB_WARN_CORRUPT_PROJECT) != 0U)
    parts[n++] = "Corrupt";
  if ((flags & MT_HUB_WARN_VERSION_MISMATCH) != 0U)
    parts[n++] = "Version";
  if ((flags & MT_HUB_WARN_MISSING_SDK) != 0U)
    parts[n++] = "No SDK";
  if ((flags & MT_HUB_WARN_MISSING_SCENE) != 0U)
    parts[n++] = "No Scene";
  if ((flags & MT_HUB_WARN_MISSING_ASSETS) != 0U)
    parts[n++] = "Assets";
  SDL_strlcpy(out_buf, "[!]", cap);
  for (size_t i = 0; i < n; ++i) {
    SDL_strlcat(out_buf, i == 0 ? " " : " / ", cap);
    SDL_strlcat(out_buf, parts[i], cap);
  }
}

static void hub_draw_preview(Studio *s, MtRect box,
                             const MtHubRecentEntry *entry) {
  const StudioTheme *th = studio_theme_current();
  studio_ui_rounded_framed(s, box, 4.0f, th->background, th->border);
  if (entry->preview_count == 0) {
    studio_ui_box(s,
                  studio_ui_area(box.x + box.width * 0.5f - 4.0f,
                                 box.y + box.height * 0.5f - 4.0f, 8.0f, 8.0f),
                  th->text_muted);
    return;
  }
  const float pad = 4.0f;
  const float iw = fmaxf(4.0f, box.width - pad * 2.0f);
  const float ih = fmaxf(4.0f, box.height - pad * 2.0f);
  for (size_t i = 0; i < entry->preview_count; ++i) {
    const MtHubPreviewBox p = entry->preview[i];
    const float rx = box.x + pad + p.x * iw;
    const float ry = box.y + pad + (1.0f - (p.y + p.h)) * ih;
    const float rw = fmaxf(3.0f, p.w * iw);
    const float rh = fmaxf(3.0f, p.h * ih);
    studio_ui_box(s, studio_ui_area(rx, ry, rw, rh), p.color_rgb);
  }
}

static void hub_draw_recent_card(Studio *s, MtRect card, int idx) {
  const StudioTheme *th = studio_theme_current();
  const MtHubRecentEntry *e = &s->edit->hub_recent.entries[idx];
  const bool warn = e->health_flags != MT_HUB_HEALTH_OK;
  const uint32_t edge = warn ? th->pause : th->border;
  studio_ui_rounded_framed(s, card, th->radius_card, th->surface, edge);
  studio_ui_left_accent_bar(s, card, warn ? th->pause : th->focus);

  const float pw = card.width >= 360.0f ? 84.0f : 56.0f;
  const float ph = card.height - 16.0f;
  hub_draw_preview(s, studio_ui_area(card.x + 10.0f, card.y + 8.0f, pw, ph), e);

  const float tx = card.x + 10.0f + pw + 10.0f;
  const float btn_area = 76.0f;
  const float tw = fmaxf(60.0f, card.width - (tx - card.x) - btn_area - 10.0f);
  studio_ui_label_ui(s, tx, card.y + 18.0f, 1, th->text_primary, e->name, tw);

  char meta[96] = {0};
  if (e->engine_version[0] != '\0') {
    SDL_snprintf(meta, sizeof(meta), "v%s  ·  %zu nodes", e->engine_version,
                 e->scene_node_count);
  } else {
    SDL_strlcpy(meta, "Project unavailable", sizeof(meta));
  }
  studio_ui_label(s, tx, card.y + 38.0f, 0, th->text_secondary, meta, tw);

  if (warn) {
    char wbuf[96] = {0};
    hub_format_warnings(e->health_flags, wbuf, sizeof(wbuf));
    studio_ui_label(s, tx, card.y + 56.0f, 0, th->pause, wbuf, tw);
    s->edit->hub_warning_badge_drawn = true;
    s->non_color_error_drawn = true;
  } else {
    studio_ui_label(s, tx, card.y + 56.0f, 0, th->play, "OK · SDK ready", tw);
  }

  const float bx = card.x + card.width - 78.0f;
  studio_ui_ui_button(s, studio_ui_area(bx, card.y + 12.0f, 46.0f, 24.0f),
                      HUB_OPEN_RECENT, idx, -1, "Open", false, false,
                      BTN_PRIMARY);
  studio_ui_button(s, studio_ui_area(bx + 50.0f, card.y + 12.0f, 20.0f, 24.0f),
                   HUB_REMOVE_RECENT, idx, -1, "x", false);
}

static void hub_draw_template_grid(Studio *s, MtRect pane) {
  const StudioTheme *th = studio_theme_current();
  const float fx = pane.x;
  float fy = pane.y;
  const float chip_gap = 6.0f;
  const float chip_w =
      fminf(84.0f, floorf((pane.width - chip_gap * (float)(HUB_CAT_COUNT - 1)) /
                          (float)HUB_CAT_COUNT));
  for (int c = 0; c < HUB_CAT_COUNT; ++c) {
    studio_ui_button(
        s,
        studio_ui_area(fx + (float)c * (chip_w + chip_gap), fy, chip_w, 26.0f),
        HUB_CAT_FILTER, c, -1, kHubCatLabels[c], s->edit->hub_cat_filter == c);
  }
  fy += 36.0f;

  const size_t fcount = hub_count_filtered(s->edit->hub_cat_filter);
  const size_t req_page =
      s->edit->hub_scroll > 0 ? (size_t)s->edit->hub_scroll : 0U;
  const MtHubPageWindow page = mt_editor_hub_paginate((MtHubPaginateSpec){
      .total_items = fcount,
      .per_page = HUB_TEMPLATES_PER_PAGE,
      .requested_page = req_page,
  });
  s->edit->hub_scroll = (int)page.current_page;

  const MtHubTemplateInfo *cur_sel =
      s->edit->hub_selected_template >= 0
          ? mt_editor_hub_template_at((size_t)s->edit->hub_selected_template)
          : NULL;
  if (!hub_template_matches_cat(cur_sel, s->edit->hub_cat_filter)) {
    const int first = hub_first_filtered(s->edit->hub_cat_filter);
    s->edit->hub_selected_template = first >= 0 ? first : 0;
  }

  int page_idx[HUB_TEMPLATES_PER_PAGE] = {0};
  const size_t shown = hub_collect_page((HubPageQuery){
      .cat = s->edit->hub_cat_filter,
      .start = page.start_index,
      .out_idx = page_idx,
      .max_out = HUB_TEMPLATES_PER_PAGE,
  });
  const float col_gap = 10.0f;
  const float row_gap = 10.0f;
  const float card_w = floorf((pane.width - col_gap) * 0.5f);
  const float card_h = 98.0f;

  if (shown == 0U) {
    studio_ui_rounded_framed(s, studio_ui_area(fx, fy, pane.width, 72.0f),
                             th->radius_card, th->surface, th->border);
    studio_ui_label(s, fx + 14.0f, fy + 36.0f, 0, th->text_secondary,
                    "No templates available in this category.",
                    pane.width - 28.0f);
  }

  for (size_t slot = 0U; slot < shown; ++slot) {
    const int tidx = page_idx[slot];
    const MtHubTemplateInfo *info = mt_editor_hub_template_at((size_t)tidx);
    if (info == NULL)
      continue;
    const int col = (int)(slot % 2U);
    const int row = (int)(slot / 2U);
    const MtRect card =
        studio_ui_area(fx + (float)col * (card_w + col_gap),
                       fy + (float)row * (card_h + row_gap), card_w, card_h);
    const bool selected = tidx == s->edit->hub_selected_template;
    const bool hov = studio_ui_hot(s, card, HUB_SELECT_TEMPLATE, tidx);
    studio_ui_rounded_framed(s, card, th->radius_card,
                             selected ? th->focus_tint
                                      : (hov ? th->hover : th->surface),
                             selected ? th->focus : th->border);
    studio_ui_left_accent_bar(s, card, selected ? th->focus : info->accent_rgb);

    studio_ui_label_ui(s, card.x + 12.0f, card.y + 20.0f, 1, th->text_primary,
                       info->title, card.width - 94.0f);
    studio_ui_label_right(s, card.x + card.width - 10.0f, card.y + 20.0f, 0,
                          th->text_muted, info->category, 78.0f);
    studio_ui_label(s, card.x + 12.0f, card.y + 48.0f, 0, th->text_secondary,
                    info->summary, card.width - 24.0f);

    char fbuf[64] = {0};
    if (info->node_count == 0U && !info->has_module) {
      SDL_strlcpy(fbuf, "0 nodes · Empty", sizeof(fbuf));
    } else {
      SDL_snprintf(fbuf, sizeof(fbuf), "%zu nodes", info->node_count);
    }
    if ((info->features & MT_TPL_FEAT_PHYSICS) != 0U)
      SDL_strlcat(fbuf, " · Phys", sizeof(fbuf));
    if ((info->features & MT_TPL_FEAT_TILEMAP) != 0U)
      SDL_strlcat(fbuf, " · Tile", sizeof(fbuf));
    if ((info->features & MT_TPL_FEAT_MULTIPLAYER) != 0U)
      SDL_strlcat(fbuf, " · Net", sizeof(fbuf));
    if ((info->features & MT_TPL_FEAT_DIALOGUE) != 0U)
      SDL_strlcat(fbuf, " · Story", sizeof(fbuf));
    if ((info->features & MT_TPL_FEAT_AUDIO_SYNC) != 0U)
      SDL_strlcat(fbuf, " · Audio", sizeof(fbuf));
    if ((info->features & MT_TPL_FEAT_CARDS_UI) != 0U)
      SDL_strlcat(fbuf, " · UI", sizeof(fbuf));
    studio_ui_label(s, card.x + 12.0f, card.y + 76.0f, 0, th->text_muted, fbuf,
                    card.width - 24.0f);
  }

  const MtRect foot =
      studio_ui_area(fx, pane.y + pane.height - 76.0f, pane.width, 76.0f);
  studio_ui_rounded_framed(s, foot, th->radius_card, th->surface, th->border);
  const MtHubTemplateInfo *sel =
      fcount > 0U
          ? mt_editor_hub_template_at((size_t)s->edit->hub_selected_template)
          : NULL;
  if (sel != NULL) {
    studio_ui_left_accent_bar(s, foot, sel->accent_rgb);
    studio_ui_label_ui(s, foot.x + 14.0f, foot.y + 24.0f, 1, th->text_primary,
                       sel->title, foot.width - 260.0f);
    studio_ui_label(s, foot.x + 14.0f, foot.y + 48.0f, 0, th->text_secondary,
                    sel->summary, foot.width - 260.0f);
  }

  char pbuf[24] = {0};
  SDL_snprintf(pbuf, sizeof(pbuf), "%zu/%zu", page.current_page + 1U,
               page.page_count);
  const float rx = foot.x + foot.width - 14.0f;
  studio_ui_ui_button(
      s, studio_ui_area(rx - 132.0f, foot.y + 12.0f, 132.0f, 28.0f),
      HUB_CREATE_TEMPLATE, s->edit->hub_selected_template, -1, "Create Project",
      sel != NULL, false, BTN_PRIMARY);
  studio_ui_button(s, studio_ui_area(rx - 132.0f, foot.y + 44.0f, 40.0f, 22.0f),
                   HUB_PAGE, -1, -1, "<", false);
  studio_ui_label(s, rx - 80.0f, foot.y + 55.0f, 0, th->text_secondary, pbuf,
                  32.0f);
  studio_ui_button(s, studio_ui_area(rx - 40.0f, foot.y + 44.0f, 40.0f, 22.0f),
                   HUB_PAGE, 1, -1, ">", false);
}

static void hub_draw_showcases(Studio *s, MtRect pane) {
  const StudioTheme *th = studio_theme_current();
  const float card_h = 104.0f;
  const float gap = 12.0f;
  for (int i = 0; i < 3; ++i) {
    const HubShowcaseSpec sc = kShowcases[i];
    const MtRect card = studio_ui_area(
        pane.x, pane.y + (float)i * (card_h + gap), pane.width, card_h);
    studio_ui_rounded_framed(s, card, th->radius_card, th->surface, th->border);
    studio_ui_left_accent_bar(s, card, sc.accent_rgb);
    studio_ui_label_ui(s, card.x + 14.0f, card.y + 24.0f, 1, th->text_primary,
                       sc.title, card.width - 170.0f);
    studio_ui_label(s, card.x + 14.0f, card.y + 48.0f, 0, th->focus, sc.genre,
                    card.width - 170.0f);
    studio_ui_label(s, card.x + 14.0f, card.y + 72.0f, 0, th->text_secondary,
                    sc.summary, card.width - 170.0f);
    studio_ui_ui_button(s,
                        studio_ui_area(card.x + card.width - 144.0f,
                                       card.y + 36.0f, 128.0f, 30.0f),
                        HUB_COPY_SHOWCASE, i, -1, "Clone Showcase", false,
                        false, BTN_PRIMARY);
  }
}

void studio_hub_draw(Studio *s) {
  if (!s || !s->edit || !s->hub_open)
    return;
  const StudioTheme *th = studio_theme_current();
  const float sw = (float)s->app.width;
  const float sh = (float)s->app.height;
  s->hit_count = 0;

  studio_ui_box(s, studio_ui_area(0.0f, 0.0f, sw, sh), th->background);

  const float cw = fminf(sw - 24.0f, 1080.0f);
  const float ch = fminf(sh - 24.0f, 636.0f);
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf((sh - ch) * 0.5f);
  const MtRect card = studio_ui_area(cx, cy, cw, ch);
  studio_ui_rounded_framed(s, card, th->radius_card, th->panel, th->border);

  /* Header */
  const MtRect hdr = studio_ui_area(cx, cy, cw, 54.0f);
  studio_ui_box(s, studio_ui_area(cx + 1.0f, cy + 53.0f, cw - 2.0f, 1.0f),
                th->separator);
  studio_ui_label_ui(s, hdr.x + 18.0f, hdr.y + 27.0f, 1, th->text_primary,
                     "Mathot Project Hub", 200.0f);
  char ver[48] = {0};
  SDL_snprintf(ver, sizeof(ver), "v%s", mt_version());
  studio_ui_rounded_framed(
      s, studio_ui_area(hdr.x + 190.0f, hdr.y + 15.0f, 62.0f, 24.0f), 4.0f,
      th->surface, th->border);
  studio_ui_label(s, hdr.x + 200.0f, hdr.y + 27.0f, 0, th->text_secondary, ver,
                  44.0f);

  const float close_w = 148.0f;
  const float close_x = hdr.x + hdr.width - close_w - 16.0f;
  if (studio_hub_can_close(s)) {
    studio_ui_button(s, studio_ui_area(close_x, hdr.y + 13.0f, close_w, 28.0f),
                     HUB_CLOSE, 0, -1, "Back to Editor", false);
  } else {
    studio_ui_button(s, studio_ui_area(close_x, hdr.y + 13.0f, close_w, 28.0f),
                     HUB_LOAD_SAMPLE, 0, -1, "Load Sample Scene", false);
  }

  const float show_w = 92.0f;
  const float rec_w = 78.0f;
  const float tpl_w = 120.0f;
  const float show_x = close_x - show_w - 12.0f;
  const float rec_x = show_x - rec_w - 6.0f;
  const float tpl_x = rec_x - tpl_w - 6.0f;
  char tpl_tab[32] = {0};
  SDL_snprintf(tpl_tab, sizeof(tpl_tab), "Templates (%zu)",
               mt_editor_hub_template_count());
  studio_ui_button(s, studio_ui_area(tpl_x, hdr.y + 13.0f, tpl_w, 28.0f),
                   HUB_TAB, 0, -1, tpl_tab, s->edit->hub_tab == 0);
  studio_ui_button(s, studio_ui_area(rec_x, hdr.y + 13.0f, rec_w, 28.0f),
                   HUB_TAB, 1, -1, "Recent", s->edit->hub_tab == 1);
  studio_ui_button(s, studio_ui_area(show_x, hdr.y + 13.0f, show_w, 28.0f),
                   HUB_TAB, 2, -1, "Showcases", s->edit->hub_tab == 2);

  /* Body */
  const float status_h = 26.0f;
  const float bx = cx + 16.0f;
  const float by = cy + 66.0f;
  const float bw = cw - 32.0f;
  const float bh = ch - 66.0f - status_h - 10.0f;

  if (s->edit->hub_tab == 1) {
    studio_ui_label_ui(s, bx, by + 10.0f, 1, th->text_primary,
                       "Recent Projects", 220.0f);
    if (s->edit->hub_recent.count == 0) {
      studio_ui_label(s, bx, by + 44.0f, 0, th->text_secondary,
                      "No recent projects yet. Create one from Templates.", bw);
    } else {
      const float gap = 10.0f;
      const float rcw = floorf((bw - gap) * 0.5f);
      const float rch = 78.0f;
      const size_t lim = s->edit->hub_recent.count < HUB_RECENT_TAB_MAX
                             ? s->edit->hub_recent.count
                             : HUB_RECENT_TAB_MAX;
      for (size_t i = 0; i < lim; ++i) {
        const int col = (int)(i % 2U);
        const int row = (int)(i / 2U);
        hub_draw_recent_card(
            s,
            studio_ui_area(bx + (float)col * (rcw + gap),
                           by + 28.0f + (float)row * (rch + gap), rcw, rch),
            (int)i);
      }
    }
  } else {
    const float lw = fmaxf(276.0f, floorf(bw * 0.31f));
    studio_ui_label_ui(s, bx, by + 10.0f, 1, th->text_primary,
                       "Recent Projects", lw);
    if (s->edit->hub_recent.count == 0) {
      studio_ui_rounded_framed(s, studio_ui_area(bx, by + 28.0f, lw, 76.0f),
                               th->radius_card, th->surface, th->border);
      studio_ui_label(s, bx + 12.0f, by + 56.0f, 0, th->text_secondary,
                      "No recent projects yet.", lw - 24.0f);
      studio_ui_label(s, bx + 12.0f, by + 76.0f, 0, th->text_muted,
                      "Pick a template to start.", lw - 24.0f);
    } else {
      const size_t lim = s->edit->hub_recent.count < HUB_RECENT_SIDE_MAX
                             ? s->edit->hub_recent.count
                             : HUB_RECENT_SIDE_MAX;
      for (size_t i = 0; i < lim; ++i) {
        hub_draw_recent_card(
            s, studio_ui_area(bx, by + 28.0f + (float)i * 88.0f, lw, 78.0f),
            (int)i);
      }
    }

    const MtRect right_pane =
        studio_ui_area(bx + lw + 16.0f, by, bw - lw - 16.0f, bh);
    if (s->edit->hub_tab == 2)
      hub_draw_showcases(s, right_pane);
    else
      hub_draw_template_grid(s, right_pane);
  }

  /* Standalone Hub feedback / status strip */
  const MtRect sbar = studio_ui_area(cx + 16.0f, cy + ch - status_h - 6.0f,
                                     cw - 32.0f, status_h);
  if (s->edit->hub_status_error) {
    studio_ui_rounded_framed(s, sbar, 4.0f, th->pause_tint, th->pause);
    studio_ui_left_accent_bar(s, sbar, th->pause);
    char ebuf[192] = {0};
    SDL_snprintf(ebuf, sizeof(ebuf), "[!] %s",
                 s->app.status[0] != '\0' ? s->app.status
                                          : "Project Hub action failed.");
    studio_ui_label(s, sbar.x + 10.0f, sbar.y + status_h * 0.5f, 0,
                    th->text_primary, ebuf, sbar.width - 20.0f);
    s->non_color_error_drawn = true;
  } else {
    studio_ui_box(s, studio_ui_area(cx + 1.0f, sbar.y - 4.0f, cw - 2.0f, 1.0f),
                  th->separator);
    const char *msg =
        s->app.status[0] != '\0'
            ? s->app.status
            : (studio_hub_can_close(s)
                   ? "Project Hub  ·  Press Esc to return to workspace."
                   : "Standalone Project Hub  ·  Create or open a project.");
    studio_ui_label(s, sbar.x + 4.0f, sbar.y + status_h * 0.5f, 0,
                    th->text_secondary, msg, sbar.width - 8.0f);
  }
  s->edit->hub_drawn = true;
}

static bool hub_pick_default_dir(const char *prefix, char *out_buf,
                                 size_t cap) {
  for (int n = 0; n < 100; ++n) {
    const int wrote =
        n == 0 ? SDL_snprintf(out_buf, cap, "mathot_%s", prefix)
               : SDL_snprintf(out_buf, cap, "mathot_%s_%d", prefix, n);
    if (wrote < 0 || wrote >= (int)cap)
      return false;
    if (!SDL_GetPathInfo(out_buf, NULL))
      return true;
  }
  return false;
}

bool studio_hub_activate(Studio *s, Hit h) {
  if (!s || !s->edit)
    return false;
  switch (h.action) {
  case HUB_OPEN:
    studio_hub_open(s);
    return true;
  case HUB_CLOSE:
    studio_hub_close(s);
    return true;
  case HUB_LOAD_SAMPLE:
    if (editor_load_sample_scene(s)) {
      s->hub_open = false;
      s->edit->hub_status_error = false;
    } else {
      s->edit->hub_status_error = true;
      studio_status(s, "Failed to load sample scene.");
    }
    return true;
  case HUB_TAB:
    if (h.index >= 0 && h.index <= 2) {
      s->edit->hub_tab = h.index;
      s->edit->hub_status_error = false;
    }
    return true;
  case HUB_CAT_FILTER:
    if (h.index >= 0 && h.index < HUB_CAT_COUNT) {
      s->edit->hub_cat_filter = h.index;
      s->edit->hub_scroll = 0;
      s->edit->hub_status_error = false;
    }
    return true;
  case HUB_PAGE: {
    const size_t fcount = hub_count_filtered(s->edit->hub_cat_filter);
    const MtHubPageWindow cur = mt_editor_hub_paginate((MtHubPaginateSpec){
        .total_items = fcount,
        .per_page = HUB_TEMPLATES_PER_PAGE,
        .requested_page =
            s->edit->hub_scroll > 0 ? (size_t)s->edit->hub_scroll : 0U,
    });
    const int next = (int)cur.current_page + h.index;
    if (next >= 0 && (size_t)next < cur.page_count) {
      s->edit->hub_scroll = next;
      s->edit->hub_status_error = false;
    }
    return true;
  }
  case HUB_SELECT_TEMPLATE:
    if (h.index >= 0 && (size_t)h.index < mt_editor_hub_template_count()) {
      s->edit->hub_selected_template = h.index;
      s->edit->hub_status_error = false;
    }
    return true;
  case HUB_CREATE_TEMPLATE: {
    const MtHubTemplateInfo *info = mt_editor_hub_template_at((size_t)h.index);
    if (info == NULL) {
      s->edit->hub_status_error = true;
      studio_status(s, "Invalid template selection.");
      return true;
    }
    char target[1024] = {0};
    if (s->edit->hub_target_dir[0] != '\0') {
      SDL_strlcpy(target, s->edit->hub_target_dir, sizeof(target));
      s->edit->hub_target_dir[0] = '\0';
    } else if (!hub_pick_default_dir(info->id, target, sizeof(target))) {
      s->edit->hub_status_error = true;
      studio_status(s, "Could not pick an empty project directory.");
      return true;
    }
    char data_dir[1024] = {0};
    hub_editor_data_path(data_dir, sizeof(data_dir));
    MtEditorProject created = {0};
    const MtResult res = mt_editor_hub_create_from_template(
        (MtHubCreateFromTemplateSpec){
            .directory = target,
            .name = info->title,
            .template_id = info->id,
            .editor_data_dir = data_dir[0] != '\0' ? data_dir : NULL,
        },
        &created);
    if (res != MT_SUCCESS || !studio_open_project(s, target)) {
      s->edit->hub_status_error = true;
      studio_status(s, "Failed to create project from template.");
      return true;
    }
    s->hub_open = false;
    s->edit->hub_status_error = false;
    return true;
  }
  case HUB_OPEN_RECENT:
    if (h.index >= 0 && (size_t)h.index < s->edit->hub_recent.count) {
      const char *path = s->edit->hub_recent.entries[h.index].path;
      if (s->has_project && studio_dirty(s)) {
        editor_request_guard(s, PENDING_OPEN_PROJECT, path, NULL);
        return true;
      }
      if (studio_open_project(s, path)) {
        s->hub_open = false;
        s->edit->hub_status_error = false;
      } else {
        const uint64_t ts =
            s->edit->hub_recent.entries[h.index].last_opened_sec;
        MtHubRecentEntry refreshed = {0};
        if (mt_editor_hub_inspect_project(path, &refreshed) == MT_SUCCESS) {
          refreshed.last_opened_sec = ts;
          s->edit->hub_recent.entries[h.index] = refreshed;
        }
        s->edit->hub_status_error = true;
        studio_status(s, "Could not open project (missing or invalid).");
      }
    }
    return true;
  case HUB_REMOVE_RECENT:
    if (h.index >= 0 && (size_t)h.index < s->edit->hub_recent.count) {
      const char *path = s->edit->hub_recent.entries[h.index].path;
      if (mt_editor_hub_recent_remove(&s->edit->hub_recent, path) ==
              MT_SUCCESS &&
          s->edit->hub_recent_path[0] != '\0') {
        (void)mt_editor_hub_recent_save(s->edit->hub_recent_path,
                                        &s->edit->hub_recent);
      }
    }
    return true;
  case HUB_COPY_SHOWCASE:
    if (h.index >= 0 && h.index < 3) {
      hub_find_showcase_root(s);
      if (s->edit->hub_showcase_root[0] == '\0') {
        s->edit->hub_status_error = true;
        studio_status(s, "Showcase directory not found.");
        return true;
      }
      char src[1150] = {0};
      char target[1024] = {0};
      SDL_snprintf(src, sizeof(src), "%s/%s", s->edit->hub_showcase_root,
                   kShowcases[h.index].dir_name);
      if (s->edit->hub_target_dir[0] != '\0') {
        SDL_strlcpy(target, s->edit->hub_target_dir, sizeof(target));
        s->edit->hub_target_dir[0] = '\0';
      } else if (!hub_pick_default_dir(kShowcases[h.index].dir_name, target,
                                       sizeof(target))) {
        s->edit->hub_status_error = true;
        studio_status(s, "Could not pick a showcase target directory.");
        return true;
      }
      char data_dir[1024] = {0};
      hub_editor_data_path(data_dir, sizeof(data_dir));
      MtEditorProject created = {0};
      if (mt_editor_hub_copy_showcase(
              (MtHubCopyShowcaseSpec){
                  .showcase_dir = src,
                  .target_dir = target,
                  .project_name = kShowcases[h.index].title,
                  .editor_data_dir = data_dir[0] != '\0' ? data_dir : NULL,
              },
              &created) == MT_SUCCESS &&
          studio_open_project(s, target)) {
        s->hub_open = false;
        s->edit->hub_status_error = false;
      } else {
        s->edit->hub_status_error = true;
        studio_status(s, "Failed to clone showcase project.");
      }
    }
    return true;
  default:
    return false;
  }
}

bool studio_hub_key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  if (!s)
    return false;
  if (code == SDLK_H && (mod & SDL_KMOD_CTRL) && (mod & SDL_KMOD_SHIFT)) {
    if (s->hub_open)
      studio_hub_close(s);
    else
      studio_hub_open(s);
    return true;
  }
  if (s->hub_open && code == SDLK_ESCAPE) {
    studio_hub_close(s);
    return true;
  }
  return s->hub_open;
}

void studio_hub_wheel(Studio *s, int delta) {
  if (!s || !s->edit || !s->hub_open || s->edit->hub_tab != 0 || delta == 0)
    return;
  (void)studio_hub_activate(
      s, (Hit){.action = HUB_PAGE, .index = delta > 0 ? 1 : -1});
}

static int hub_find_template_index(const char *id) {
  if (id == NULL)
    return -1;
  const size_t total = mt_editor_hub_template_count();
  for (size_t i = 0; i < total; ++i) {
    const MtHubTemplateInfo *info = mt_editor_hub_template_at(i);
    if (info != NULL && SDL_strcmp(info->id, id) == 0)
      return (int)i;
  }
  return -1;
}

static bool hub_write_outdated_proj(const char *dir) {
  char path[1150] = {0};
  if (SDL_snprintf(path, sizeof(path), "%s/project.mtproj", dir) >=
      (int)sizeof(path))
    return false;
  static const char kBody[] =
      "name=OldDemo\nengine=1.0.0\nmain_scene=scenes/main.mtscene\n";
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < sizeof(kBody) - 1U; ++i) {
    hash ^= (uint64_t)(unsigned char)kBody[i];
    hash *= 1099511628211ULL;
  }
  static const char kHex[] = "0123456789abcdef";
  char hex[17] = {0};
  for (int i = 0; i < 16; ++i)
    hex[i] = kHex[(hash >> (unsigned)((15 - i) * 4)) & 0xfU];
  FILE *fp = fopen(path, "wb");
  if (fp == NULL)
    return false;
  const bool ok = fputs("mathot-project-v1\nchecksum=", fp) != EOF &&
                  fputs(hex, fp) != EOF && fputc('\n', fp) != EOF &&
                  fputs(kBody, fp) != EOF;
  return fclose(fp) == 0 && ok;
}

bool studio_check_hub(Studio *s, int step, const char *tmp_dir, bool compact) {
  if (!s || !s->edit || !tmp_dir || tmp_dir[0] == '\0')
    return false;
  char healthy_dir[1024] = {0};
  char old_dir[1024] = {0};
  char deleted_dir[1024] = {0};
  char new_mv_dir[1024] = {0};
  char new_empty_dir[1024] = {0};
  char missing_dir[1024] = {0};
  char recent_file[1024] = {0};
  SDL_snprintf(healthy_dir, sizeof(healthy_dir), "%s/healthy_plat", tmp_dir);
  SDL_snprintf(old_dir, sizeof(old_dir), "%s/outdated_proj", tmp_dir);
  SDL_snprintf(deleted_dir, sizeof(deleted_dir), "%s/deleted_recent", tmp_dir);
  SDL_snprintf(new_mv_dir, sizeof(new_mv_dir), "%s/new_mv", tmp_dir);
  SDL_snprintf(new_empty_dir, sizeof(new_empty_dir), "%s/new_empty_2d",
               tmp_dir);
  SDL_snprintf(missing_dir, sizeof(missing_dir), "%s/missing_project", tmp_dir);
  SDL_snprintf(recent_file, sizeof(recent_file), "%s/hub_recent.txt", tmp_dir);
  const int empty_idx = hub_find_template_index("empty_2d");
  const int showcase_idx = hub_find_template_index("minimal_showcase");
  const int mv_idx = hub_find_template_index("metroidvania");
  const int last_idx = (int)mt_editor_hub_template_count() - 1;
  if (empty_idx < 0 || showcase_idx < 0 || mv_idx < 0 || last_idx < 16)
    return false;

  switch (step) {
  case 0: {
    /* D17.1: Standalone Hub startup (no workspace drawn, 0 nodes/rules/HUD/demo
     * textures). */
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        s->ui_clipped_count != 0 || mt_editor_hub_template_count() < 15U ||
        s->app.scene.count != 0U || s->app.selected != SIZE_MAX ||
        s->app.rule_count != 0U || s->studio_rule_count != 0 ||
        s->game_ui.count != 0 || s->valley.id != 0U || s->builtin_count != 0 ||
        s->count != 0 || s->sky || s->has_project || s->sample_scene_loaded)
      return false;
    /* Missing project open must fail without modifying state or disk. */
    if (studio_open_project(s, missing_dir) || !s->hub_open || s->has_project ||
        s->app.scene.count != 0U || SDL_GetPathInfo(missing_dir, NULL))
      return false;
    /* Seed missing recent entry so standalone Hub renders & tests clicking it.
     */
    SDL_strlcpy(s->edit->hub_recent_path, recent_file,
                sizeof(s->edit->hub_recent_path));
    s->edit->hub_recent = (MtHubRecentList){0};
    if (mt_editor_hub_recent_record(&s->edit->hub_recent, missing_dir, 50ULL) !=
        MT_SUCCESS)
      return false;
    /* Esc with no active project/sample must keep Hub open and scene empty. */
    SDL_Event esc = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .key = SDLK_ESCAPE, .down = 1}};
    return SDL_PushEvent(&esc);
  }
  case 1:
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        s->ui_clipped_count != 0 || s->app.scene.count != 0U ||
        s->app.rule_count != 0U || s->studio_rule_count != 0 ||
        s->game_ui.count != 0 || s->valley.id != 0U || s->builtin_count != 0 ||
        s->sample_scene_loaded)
      return false;
    /* Clicking a missing recent project in standalone Hub must fail cleanly. */
    return studio_test_click(s, HUB_OPEN_RECENT, 0);
  case 2:
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        !s->edit->hub_status_error || !s->non_color_error_drawn ||
        s->has_project || s->app.scene.count != 0U ||
        SDL_GetPathInfo(missing_dir, NULL) || s->ui_clipped_count != 0)
      return false;
    /* Sample scene loads ONLY via explicit Load Sample Scene selection. */
    return studio_test_click(s, HUB_LOAD_SAMPLE, 0);
  case 3: {
    if (s->hub_open || !s->edit->workspace_drawn || s->has_project ||
        !s->sample_scene_loaded || !s->sky || s->app.scene.count != 7U ||
        s->var_store.count != 1U || s->studio_rule_count != 3 ||
        s->timeline_bank.count != 1 || s->game_ui.count != 1 ||
        s->game_ui.bindings.count != 1U || s->valley.id == 0U ||
        s->builtin_count != 6 || s->ui_clipped_count != 0)
      return false;
    char data_dir[1024] = {0};
    hub_editor_data_path(data_dir, sizeof(data_dir));
    MtEditorProject p1 = {0};
    MtEditorProject p2 = {0};
    MtEditorProject p3 = {0};
    if (mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = healthy_dir,
                .name = "Healthy Plat",
                .template_id = "platformer",
                .editor_data_dir = data_dir[0] != '\0' ? data_dir : NULL,
            },
            &p1) != MT_SUCCESS)
      return false;
    if (mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = old_dir,
                .name = "Old Demo",
                .template_id = "blank",
                .editor_data_dir = data_dir[0] != '\0' ? data_dir : NULL,
            },
            &p2) != MT_SUCCESS)
      return false;
    if (mt_editor_hub_create_from_template(
            (MtHubCreateFromTemplateSpec){
                .directory = deleted_dir,
                .name = "Deleted Demo",
                .template_id = "blank",
                .editor_data_dir = data_dir[0] != '\0' ? data_dir : NULL,
            },
            &p3) != MT_SUCCESS)
      return false;
    char del_mtproj[1150] = {0};
    SDL_snprintf(del_mtproj, sizeof(del_mtproj), "%s/project.mtproj",
                 deleted_dir);
    (void)SDL_RemovePath(del_mtproj);
    char old_sdk[1150] = {0};
    SDL_snprintf(old_sdk, sizeof(old_sdk), "%s/include/mathot_sdk2d.h",
                 old_dir);
    (void)SDL_RemovePath(old_sdk);
    if (!hub_write_outdated_proj(old_dir))
      return false;
    SDL_strlcpy(s->edit->hub_recent_path, recent_file,
                sizeof(s->edit->hub_recent_path));
    s->edit->hub_recent = (MtHubRecentList){0};
    if (mt_editor_hub_recent_record(&s->edit->hub_recent, deleted_dir, 90ULL) !=
            MT_SUCCESS ||
        mt_editor_hub_recent_record(&s->edit->hub_recent, old_dir, 100ULL) !=
            MT_SUCCESS ||
        mt_editor_hub_recent_record(&s->edit->hub_recent, healthy_dir,
                                    200ULL) != MT_SUCCESS ||
        mt_editor_hub_recent_save(recent_file, &s->edit->hub_recent) !=
            MT_SUCCESS)
      return false;
    s->edit->hub_recent = (MtHubRecentList){0};
    if (mt_editor_hub_recent_load(recent_file, &s->edit->hub_recent) !=
            MT_SUCCESS ||
        s->edit->hub_recent.count != 3U)
      return false;
    const MtHubRecentEntry *e_ok = &s->edit->hub_recent.entries[0];
    const MtHubRecentEntry *e_bad = &s->edit->hub_recent.entries[1];
    const MtHubRecentEntry *e_del = &s->edit->hub_recent.entries[2];
    if (e_ok->health_flags != MT_HUB_HEALTH_OK || e_ok->preview_count == 0U)
      return false;
    if ((e_bad->health_flags & MT_HUB_WARN_MISSING_SDK) == 0U ||
        (e_bad->health_flags & MT_HUB_WARN_VERSION_MISMATCH) == 0U)
      return false;
    if ((e_del->health_flags & MT_HUB_WARN_MISSING_PROJECT) == 0U)
      return false;
    s->edit->hub_warning_badge_drawn = false;
    SDL_Event ev = {.key = {.type = SDL_EVENT_KEY_DOWN,
                            .key = SDLK_H,
                            .mod = SDL_KMOD_CTRL | SDL_KMOD_SHIFT,
                            .down = 1}};
    return SDL_PushEvent(&ev);
  }
  case 4:
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        !s->edit->hub_warning_badge_drawn || !s->non_color_error_drawn ||
        s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_CAT_FILTER, 2);
  case 5:
    if (s->edit->hub_cat_filter != 2 || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_SELECT_TEMPLATE, mv_idx);
  case 6:
    if (s->edit->hub_selected_template != mv_idx || s->ui_clipped_count != 0)
      return false;
    SDL_strlcpy(s->edit->hub_target_dir, new_mv_dir,
                sizeof(s->edit->hub_target_dir));
    return studio_test_click(s, HUB_CREATE_TEMPLATE, mv_idx);
  case 7: {
    if (!s->has_project || s->hub_open || !s->edit->workspace_drawn ||
        s->sample_scene_loaded || s->app.scene.count != 7U ||
        s->edit->hub_recent.count != 4U)
      return false;
    SDL_Event ev = {.key = {.type = SDL_EVENT_KEY_DOWN,
                            .key = SDLK_H,
                            .mod = SDL_KMOD_CTRL | SDL_KMOD_SHIFT,
                            .down = 1}};
    return SDL_PushEvent(&ev);
  }
  case 8:
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        s->ui_clipped_count != 0)
      return false;
    /* Click deleted recent entry (index 3) while active project is open. */
    return studio_test_click(s, HUB_OPEN_RECENT, 3);
  case 9:
    /* Active project must remain intact and Hub stays open with warning. */
    if (!s->hub_open || !s->edit->hub_drawn || !s->edit->hub_status_error ||
        !s->non_color_error_drawn || !s->has_project ||
        SDL_strcmp(s->project.name, "Metroidvania") != 0 ||
        s->app.scene.count != 7U || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_TAB, 1);
  case 10:
    if (s->edit->hub_tab != 1 || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_TAB, 2);
  case 11: {
    if (s->edit->hub_tab != 2 || s->ui_clipped_count != 0)
      return false;
    /* With an active project, Esc returns cleanly to the workspace. */
    SDL_Event esc = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .key = SDLK_ESCAPE, .down = 1}};
    return SDL_PushEvent(&esc);
  }
  case 12:
    if (s->hub_open || !s->edit->workspace_drawn || !s->has_project ||
        s->ui_clipped_count != 0)
      return false;
    /* Dirty the active project and verify Close Project triggers save guard. */
    editor_command(s, MT_ECMD_ADD_NODE);
    if (!studio_dirty(s) || s->app.scene.count != 8U)
      return false;
    editor_request_guard(s, PENDING_CLOSE_PROJECT, NULL, NULL);
    return s->edit->pending == PENDING_CLOSE_PROJECT;
  case 13:
    if (s->edit->pending != PENDING_CLOSE_PROJECT || s->hub_open)
      return false;
    return studio_test_click(s, PROMPT_CANCEL, 0);
  case 14:
    if (s->edit->pending != PENDING_NONE || s->hub_open || !s->has_project ||
        s->app.scene.count != 8U || !studio_dirty(s))
      return false;
    editor_request_guard(s, PENDING_CLOSE_PROJECT, NULL, NULL);
    return s->edit->pending == PENDING_CLOSE_PROJECT;
  case 15:
    if (s->edit->pending != PENDING_CLOSE_PROJECT)
      return false;
    return studio_test_click(s, PROMPT_DISCARD, 0);
  case 16: {
    /* Closing project returns to clean standalone Hub where Esc is blocked. */
    if (s->edit->pending != PENDING_NONE || !s->hub_open ||
        !s->edit->hub_drawn || s->edit->workspace_drawn || s->has_project ||
        s->sample_scene_loaded || s->app.scene.count != 0U ||
        studio_hub_can_close(s) || s->ui_clipped_count != 0)
      return false;
    SDL_Event esc = {
        .key = {.type = SDL_EVENT_KEY_DOWN, .key = SDLK_ESCAPE, .down = 1}};
    return SDL_PushEvent(&esc);
  }
  case 17:
    if (!s->hub_open || !s->edit->hub_drawn || s->edit->workspace_drawn ||
        s->has_project || s->app.scene.count != 0U || s->ui_clipped_count != 0)
      return false;
    /* D17.2: Verify 17+ template pagination across all 3 pages and Empty 2D. */
    s->edit->hub_cat_filter = 0;
    s->edit->hub_scroll = 0;
    return studio_test_click(s, HUB_TAB, 0);
  case 18:
    if (s->edit->hub_tab != 0 || s->edit->hub_cat_filter != 0 ||
        s->edit->hub_scroll != 0 || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_PAGE, 1);
  case 19:
    if (s->edit->hub_scroll != 1 || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_PAGE, 1);
  case 20:
    /* Page 3/3 shows templates beyond index 15 (17th template selectable). */
    if (s->edit->hub_scroll != 2 || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, HUB_SELECT_TEMPLATE, last_idx);
  case 21:
    if (s->edit->hub_selected_template != last_idx || s->ui_clipped_count != 0)
      return false;
    /* Switch to Core category: includes Empty 2D + Minimal Technical Showcase
     * and auto-selects Empty 2D (index 0). */
    return studio_test_click(s, HUB_CAT_FILTER, 1);
  case 22:
    if (s->edit->hub_cat_filter != 1 || s->edit->hub_scroll != 0 ||
        s->edit->hub_selected_template != empty_idx || s->ui_clipped_count != 0)
      return false;
    SDL_strlcpy(s->edit->hub_target_dir, new_empty_dir,
                sizeof(s->edit->hub_target_dir));
    return studio_test_click(s, HUB_CREATE_TEMPLATE, empty_idx);
  case 23: {
    char empty_mod[1150] = {0};
    char empty_sdk[1150] = {0};
    SDL_snprintf(empty_mod, sizeof(empty_mod), "%s/src/game_module.c",
                 new_empty_dir);
    SDL_snprintf(empty_sdk, sizeof(empty_sdk), "%s/include/mathot_sdk2d.h",
                 new_empty_dir);
    if (!s->has_project || s->hub_open || !s->edit->workspace_drawn ||
        s->sample_scene_loaded || s->app.scene.count != 0U ||
        s->var_store.count != 0U || s->studio_rule_count != 0 ||
        s->game_ui.count != 0 || SDL_GetPathInfo(empty_mod, NULL) ||
        SDL_GetPathInfo(empty_sdk, NULL) || s->ui_clipped_count != 0)
      return false;
    printf("HUB_TEST_OK compact=%d templates=%zu recent=%zu warnings=1 "
           "created=metroidvania empty_2d=1 pages_17=1 empty_start=1 "
           "esc_blocked=1 missing_recent=1 close_guard=1 sample_explicit=1 "
           "clipped=0\n",
           compact ? 1 : 0, mt_editor_hub_template_count(),
           s->edit->hub_recent.count);
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}

bool studio_check_hub_open(Studio *s, bool expect_open, const char *path) {
  if (!s || !s->edit || !path || path[0] == '\0')
    return false;
  if (expect_open) {
    if (!s->has_project || s->hub_open || !s->edit->workspace_drawn ||
        s->edit->hub_drawn || s->ui_clipped_count != 0)
      return false;
    printf("HUB_OPEN_TEST_OK opened=1 hub=0 nodes=%zu clipped=0\n",
           s->app.scene.count);
    fflush(stdout);
    return true;
  }
  if (s->has_project || !s->hub_open || s->edit->workspace_drawn ||
      !s->edit->hub_drawn || !s->edit->hub_status_error ||
      !s->non_color_error_drawn || s->app.scene.count != 0U ||
      s->ui_clipped_count != 0)
    return false;
  printf("HUB_OPEN_TEST_OK opened=0 hub=1 fallback=1 clipped=0\n");
  fflush(stdout);
  return true;
}
