#include "studio.h"
#include <math.h>

enum {
  BASE = 0x16191f,
  BAR = 0x20242c,
  PANEL = 0x1c2027,
  LINE = 0x323842,
  FIELD = 0x11151b,
  LIGHT = 0xeaf0fc,
  DIM = 0x9daabd,
  ACCENT = 0x62e8cc,
  SELECTED = 0x17433f,
  HOVER = 0x303844,
  RED = 0xff8484,
  GOLD = 0xffc56f
};
static float channel(unsigned x) {
  const float v = (float)(x & 255) / 255;
  return v < 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}
static MtColor color(unsigned rgb) {
  return (MtColor){channel(rgb >> 16), channel(rgb >> 8), channel(rgb), 1};
}
static MtRect area(float x, float y, float w, float h) {
  return (MtRect){x, y, w, h};
}

bool studio_inside(MtRect r, MtVec2 p) {
  return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y &&
         p.y < r.y + r.height;
}

static void box(Studio *s, MtRect r, unsigned rgb) {
  if (mt_ui_rect(s->renderer, r, color(rgb)) != MT_SUCCESS)
    s->ok = false;
}
static void border(Studio *s, MtRect r, unsigned rgb) {
  box(s, area(r.x, r.y, r.width, 1), rgb);
  box(s, area(r.x, r.y + r.height - 1, r.width, 1), rgb);
  box(s, area(r.x, r.y, 1, r.height), rgb);
  box(s, area(r.x + r.width - 1, r.y, 1, r.height), rgb);
}

static void pill(Studio *s, MtRect r, unsigned rgb) {
  box(s, area(r.x + 3, r.y, r.width - 6, r.height), rgb);
  for (int i = 0; i < 3; ++i) {
    float inset = i == 0 ? 3 : i == 1 ? 1 : 0;
    box(s, area(r.x + (float)i, r.y + inset, 1, r.height - 2 * inset), rgb);
    box(s,
        area(r.x + r.width - 1 - (float)i, r.y + inset, 1,
             r.height - 2 * inset),
        rgb);
  }
}

static void image(Studio *s, MtTexture tex, MtRect r, unsigned tint) {
  if (mt_ui_panel(s->renderer, tex, r, color(tint)) != MT_SUCCESS)
    s->ok = false;
}
static void icon(Studio *s, int i, float x, float y, unsigned tint) {
  image(s, s->icons[i], area(x, y, 20, 20), tint);
}
static void label(Studio *s, float x, float y, int font, unsigned tint,
                  const char *text, float limit) {
  float end = x + limit;
  x = roundf(x);
  y = roundf(y);
  while (*text) {
    int i = studio_glyph(SDL_StepUTF8(&text, NULL));
    const int advance = s->advances[font][i];
    if (x + (float)advance > end)
      break;
    if (s->glyph[font][i].id)
      image(s, s->glyph[font][i], area(x - 1, y - 13, 24, 26), tint);
    x += (float)advance;
  }
}
static void stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
                   unsigned rgb) {
  const MtLine2 l = {.start = from,
                     .end = to,
                     .color = color(rgb),
                     .thickness = thickness,
                     .screen_space = true};
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1}, &l, 1) !=
      MT_SUCCESS)
    s->ok = false;
}
static bool hot(Studio *s, MtRect r, Action a, int i) {
  if (s->hit_count < HIT_MAX)
    s->hits[s->hit_count++] = (Hit){r, a, i};
  return studio_inside(r, s->mouse);
}
static void button(Studio *s, MtRect r, Action a, int i, int glyph,
                   const char *name, bool active) {
  bool hover = hot(s, r, a, i);
  bool play = a == COMMAND && i == MT_ECMD_TOGGLE_PLAY;
  unsigned fg = play ? FIELD : active ? ACCENT : hover ? LIGHT : 0xc8d1df;
  unsigned bg = play     ? (s->app.playing ? RED
                            : hover        ? 0x99ffe6
                                           : ACCENT)
                : hover  ? HOVER
                : active ? SELECTED
                         : 0x282d36;
  pill(s, r, bg);
  float mid = r.y + r.height * .5f;
  float left = r.x + (name ? (play ? 15 : 10) : (r.width - 20) * .5f);
  if (glyph >= 0)
    icon(s, glyph, left, mid - 10, fg);
  if (name)
    label(s, left + (glyph >= 0 ? 26 : 0), mid, 1, fg, name,
          r.width - (glyph >= 0 ? 37 : 12));
}

static void thumbnail(Studio *s, Media *m, MtRect r) {
  if (!m || m->broken || m->audio) {
    icon(s, m && !m->broken && m->audio ? 14 : 13, r.x + r.width / 2 - 10,
         r.y + r.height / 2 - 10, m && !m->broken && m->audio ? ACCENT : RED);
    return;
  }
  const float w = fminf(r.width, r.height * m->aspect), h = w / m->aspect;
  image(s, m->texture,
        area(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h),
        0xffffff);
}

static void viewport(Studio *s, MtEditorScene *scene) {
  MtEditorApp *a = &s->app;
  MtRect v = s->layout.viewport;
  float cx = v.x + v.width / 2, cy = v.y + v.height / 2, z = a->camera.zoom;
  if (s->sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    image(s, s->valley, area(cx - w / 2, cy - w * .375f, w, w * .75f),
          0xffffff);
  }
  const float ox = cx - a->camera.position.x * z,
              oy = cy + a->camera.position.y * z;
  if (s->grid && !a->playing) {
    const MtColor faint = {.8f, .9f, 1, .085f};
    float d = z * a->grid_size;
    while (d < 24)
      d *= 2;
    for (float x = v.x + fmodf(ox - v.x, d); x < v.x + v.width; x += d)
      mt_ui_rect(s->renderer, area(floorf(x), v.y, 1, v.height), faint);
    for (float y = v.y + fmodf(oy - v.y, d); y < v.y + v.height; y += d)
      mt_ui_rect(s->renderer, area(v.x, floorf(y), v.width, 1), faint);
  }
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (!a->tiles[i])
      continue;
    const float x =
        ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
    const float y =
        oy - (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
    MtColor c = color(a->tiles[i] == 2 ? RED : ACCENT);
    c.a = .47f;
    mt_ui_rect(s->renderer, area(x, y, z, z), c);
  }
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const MtTransform2 t = n->transform;
    const MtVec2 center = {ox + t.translation.x * z, oy - t.translation.y * z};
    const MtVec2 size = {fabsf(t.scale.x) * z, fabsf(t.scale.y) * z};
    if (size.x <= 0 || size.y <= 0)
      continue;
    Media *m = studio_find(s, n->asset);
    if (m && m->texture.id) {
      MtSprite sprite = {.texture = m->texture,
                         .center = center,
                         .size = size,
                         .radians = t.radians,
                         .screen_space = true,
                         .tint = {1, 1, 1, 1}};
      if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1}, &sprite,
                              1) != MT_SUCCESS)
        s->ok = false;
    } else {
      box(s, area(center.x - size.x / 2, center.y - size.y / 2, size.x, size.y),
          0x973b65);
      label(s, center.x - 14, center.y, 1, LIGHT, "Eksik", 40);
    }
  }
  if (!a->playing && a->selected < scene->count &&
      scene->nodes[a->selected].visible) {
    MtTransform2 t = scene->nodes[a->selected].transform;
    MtVec2 p[4];
    for (int i = 0; i < 4; ++i) {
      MtVec2 q = mt_transform2_point(
          t, (MtVec2){i == 0 || i == 3 ? -.5f : .5f, i < 2 ? .5f : -.5f});
      p[i] = (MtVec2){ox + q.x * z, oy - q.y * z};
    }
    for (int i = 0; i < 4; ++i)
      stroke(s, p[i], p[(i + 1) % 4], 2, ACCENT);
    for (int i = 0; i < 4; ++i) {
      box(s, area(roundf(p[i].x) - 4, roundf(p[i].y) - 4, 8, 8), FIELD);
      box(s, area(roundf(p[i].x) - 3, roundf(p[i].y) - 3, 6, 6), ACCENT);
    }
  }
}

static void top(Studio *s) {
  MtEditorLayout l = s->layout;
  box(s, l.toolbar, BAR);
  const MtVec2 mark[] = {{18, 39}, {24, 17}, {33, 32}, {43, 17}, {49, 39}};
  for (int i = 0; i < 4; ++i)
    stroke(s, mark[i], mark[i + 1], 4, ACCENT);
  label(s, 58, 29, 2, LIGHT, "mathot", 79);
  box(s, area(130, 14, 1, 28), LINE);
  button(s, l.buttons[0], COMMAND, MT_ECMD_ADD_NODE, 0, "Nesne", false);
  button(s, l.buttons[1], COMMAND, MT_ECMD_UNDO, 1, NULL, false);
  button(s, l.buttons[2], COMMAND, MT_ECMD_REDO, 2, NULL, false);
  button(s, l.buttons[3], COMMAND, MT_ECMD_TOGGLE_SNAP, 3, "Hizala",
         s->app.grid_snap);
  button(s, l.buttons[4], COMMAND, MT_ECMD_TOGGLE_PLAY, s->app.playing ? 18 : 4,
         s->app.playing ? "Durdur" : "Oynat", true);
  button(s, l.buttons[5], COMMAND, MT_ECMD_SAVE_SCENE, 5, "Kaydet", false);
  button(s, area(l.toolbar.width - 160, 11, 36, 34), COMMAND,
         MT_ECMD_LOAD_SCENE, 6, NULL, false);
  MtRect v = l.viewport;
  box(s, area(v.x, v.y - 40, v.width, 40), BASE);
  box(s, area(v.x, v.y - 40, v.width, 1), LINE);
  icon(s, 7, v.x + 14, v.y - 30, ACCENT);
  label(s, v.x + 42, v.y - 20, 1, LIGHT,
        s->app.playing ? "Önizleme" : "Sahne 2D", 106);
  const float end = v.x + v.width;
  char zoom[32];
  SDL_snprintf(zoom, sizeof(zoom), "%%%d",
               (int)roundf(s->app.camera.zoom / s->home_zoom * 100));
  button(s, area(end - 212, v.y - 34, 32, 28), BACKDROP, 0, 13, NULL, s->sky);
  button(s, area(end - 174, v.y - 34, 32, 28), GRID, 0, 3, NULL, s->grid);
  button(s, area(end - 136, v.y - 34, 32, 28), CENTER, 0, 17, NULL, false);
  label(s, end - 82, v.y - 20, 1, DIM, zoom, 78);
}

static void tree(Studio *s, MtEditorScene *scene) {
  MtRect r = s->layout.hierarchy;
  box(s, r, PANEL);
  box(s, area(r.x, r.y, r.width, 1), LINE);
  icon(s, 7, 14, r.y + 12, DIM);
  label(s, 43, r.y + 22, 1, LIGHT, "Sahne ağacı", 130);
  char number[32];
  SDL_snprintf(number, sizeof(number), "%zu", scene->count);
  label(s, r.width - 35, r.y + 22, 1, DIM, number, 34);
  int rows = (int)((r.height - 104) / 32);
  s->row = SDL_clamp(s->row, 0, SDL_max(0, (int)scene->count - rows));
  for (int j = 0; j < rows && s->row + j < (int)scene->count; ++j) {
    int i = s->row + j;
    const MtEditorNode *n = &scene->nodes[i];
    const float y = r.y + 44 + (float)j * 32;
    const MtRect item = area(8, y, r.width - 16, 30);
    bool hover = hot(s, item, SELECT, i);
    bool selected = (size_t)i == s->app.selected;
    if (selected || hover)
      pill(s, item, selected ? SELECTED : HOVER);
    Media *m = studio_find(s, n->asset);
    thumbnail(s, m, area(17, y + 4, 24, 22));
    label(s, 50, y + 15, selected,
          selected     ? ACCENT
          : n->visible ? LIGHT
                       : DIM,
          n->name, r.width - 98);
    hover = hot(s, area(r.width - 41, y, 32, 30), VISIBLE, i);
    icon(s, n->visible ? 8 : 23, r.width - 35, y + 5, hover ? ACCENT : DIM);
  }
  float base = r.y + r.height - 45;
  box(s, area(0, base - 9, r.width, 1), LINE);
  const float spacing = (r.width - 20) / 3;
  for (int i = 0; i < 3; ++i)
    button(s, area(12 + spacing * (float)i, base, spacing - 4, 34), TOOL, i,
           i + 9, NULL, s->app.tool == (MtEditorTool)i);
}

static void inspector(Studio *s, MtEditorScene *scene) {
  const MtRect r = s->layout.inspector;
  const float x = r.x + 16, w = r.width - 32, y = r.y;
  box(s, r, PANEL);
  box(s, area(r.x, r.y, r.width, 1), LINE);
  icon(s, 15, x, y + 12, DIM);
  label(s, x + 29, y + 22, 1, LIGHT, "Özellikler", 186);
  box(s, area(r.x, y + 44, r.width, 1), LINE);
  if (s->app.selected >= scene->count) {
    label(s, x, y + 80, 0, DIM, "Bir nesne seçin", w);
    return;
  }
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  const MtTransform2 t = n->transform;
  Media *m = studio_find(s, n->asset);
  MtRect field = area(x, y + 61, w - 40, 36);
  bool hover = hot(s, field, RENAME, 0);
  pill(s, field, hover ? HOVER : FIELD);
  if (s->editing)
    border(s, field, ACCENT);
  icon(s, 22, x + 9, y + 69, ACCENT);
  label(s, x + 37, y + 79, 1, LIGHT, s->editing ? s->input : n->name, w - 86);
  button(s, area(x + w - 34, y + 61, 34, 36), COMMAND, MT_ECMD_DELETE_NODE, 16,
         NULL, false);
  icon(s, 12, x, y + 117, ACCENT);
  label(s, x + 28, y + 127, 1, LIGHT, "Dönüşüm", w - 28);
  const char *names[] = {"Konum", "Ölçek", "Dönüş"};
  float vals[] = {t.translation.x, t.translation.y, t.scale.x, t.scale.y,
                  t.radians * 57.29578f};
  const float bw = floorf((w - 74) / 2);
  for (int i = 0; i < 5; ++i) {
    float fy = y + 149 + 40 * (float)(i / 2);
    float fx = x + 68 + (float)(i % 2) * (bw + 6);
    if (i % 2 == 0)
      label(s, x, fy + 15, 0, DIM, names[i / 2], 67);
    MtRect b = area(fx, fy, i == 4 ? w - 68 : bw, 30);
    hover = hot(s, b, PROPERTY, i);
    pill(s, b, hover || s->field == i ? HOVER : FIELD);
    label(s, fx + 8, fy + 15, 1,
          i == 4  ? GOLD
          : i % 2 ? ACCENT
                  : RED,
          i == 4  ? "°"
          : i % 2 ? "Y"
                  : "X",
          18);
    char value[40];
    SDL_snprintf(value, sizeof(value), "%.2f", (double)vals[i]);
    label(s, fx + 26, fy + 15, 0, LIGHT, value, b.width - 27);
  }
  box(s, area(r.x, y + 280, r.width, 1), LINE);
  icon(s, 13, x, y + 296, ACCENT);
  label(s, x + 28, y + 306, 1, LIGHT, "Görsel", w - 28);
  pill(s, area(x, y + 329, w, 92), FIELD);
  thumbnail(s, m, area(x + 10, y + 338, w - 20, 74));
  label(s, x, y + 440, 0, m && !m->broken ? DIM : RED, n->asset, w);
  box(s, area(r.x, y + 463, r.width, 1), LINE);
  icon(s, 19, x, y + 480, ACCENT);
  char rules[80];
  SDL_snprintf(rules, sizeof(rules), "Kurallar  ·  %zu", s->app.rule_count);
  label(s, x + 28, y + 490, 1, LIGHT, rules, w - 28);
  if (s->app.playing) {
    SDL_snprintf(rules, sizeof(rules), "Puan  %lld",
                 (long long)s->app.preview_score);
    label(s, x, y + 531, 1, GOLD, rules, w);
  } else
    button(s, area(x, y + 514, w, 34), COMMAND, MT_ECMD_ADD_RULE, 0,
           "Puan kuralı ekle", false);
  if (r.height >= 620)
    button(s, area(x, y + r.height - 50, w, 34), COMMAND,
           MT_ECMD_EXPORT_MANIFEST, 21, "Varlık listesi yaz", false);
}

static void browser(Studio *s) {
  float w = s->layout.inspector.x, y = s->layout.statusbar.y - 172;
  box(s, area(0, y, w, 172), BASE);
  box(s, area(0, y, w, 1), LINE);
  icon(s, 6, 15, y + 13, ACCENT);
  label(s, 44, y + 23, 1, LIGHT, "Varlıklar", 100);
  const char *filters[] = {"Tümü", "Görsel", "Ses"};
  for (int i = 0; i < 3; ++i)
    button(s, area(141 + (float)i * 72, y + 10, 66, 26), FILTER, i, -1,
           filters[i], s->filter == i);
  label(s, 380, y + 23, 0, DIM,
        w < 800 ? "PNG veya WAV bırak" : "PNG veya WAV dosyasını buraya bırak",
        w - 488);
  const int columns = (int)((w - 20) / 118);
  int indices[LIB_MAX], count = 0;
  for (int i = 0; i < s->count; ++i)
    if (!s->filter || s->filter == (s->media[i].audio ? 2 : 1))
      indices[count++] = i;
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - columns, 0));
  if (count > columns) {
    button(s, area(w - 84, y + 9, 32, 28), BROWSER_PREV, 0, -1, "<", false);
    button(s, area(w - 46, y + 9, 32, 28), BROWSER_NEXT, 0, -1, ">", false);
  }
  if (!count)
    label(s, 22, y + 93, 0, DIM, "Bu filtrede varlık yok.", 340);
  for (int j = 0; j < columns && j + s->offset < count; ++j) {
    int i = indices[j + s->offset];
    Media *m = &s->media[i];
    float x = 14 + (float)j * 118;
    MtRect b = area(x, y + 48, 108, 110);
    bool hover = hot(s, b, ASSET, i);
    bool selected =
        s->app.selected < s->app.scene.count &&
        SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m->path) == 0;
    pill(s, b, hover ? HOVER : selected ? SELECTED : BAR);
    pill(s, area(x + 4, y + 52, 100, 74), FIELD);
    thumbnail(s, m, area(x + 9, y + 57, 90, 64));
    label(s, x + 10, y + 142, 0,
          m->broken  ? RED
          : selected ? ACCENT
                     : LIGHT,
          m->name, 90);
    if (selected || hover)
      box(s, area(x + 4, y + 156, 100, 2), ACCENT);
  }
}

bool studio_draw(Studio *s) {
  s->hit_count = 0;
  s->ok = true;
  MtEditorScene *scene =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  viewport(s, scene);
  tree(s, scene);
  inspector(s, scene);
  browser(s);
  top(s);
  MtRect bar = s->layout.statusbar;
  box(s, bar, FIELD);
  label(s, 14, bar.y + 14, 0, DIM, s->app.status, bar.width - 355);
  const char *hint = "Sağ tuş: Kaydır    ·    Tekerlek: Yakınlaştır";
  for (int i = s->hit_count - 1; i >= 0; --i) {
    Hit h = s->hits[i];
    if (!studio_inside(h.area, s->mouse))
      continue;
    switch (h.action) {
    case RENAME:
      hint = "Nesne adını düzenle";
      break;
    case PROPERTY:
      hint = "Yatay sürükle   ·   Shift ile ince ayar";
      break;
    case ASSET:
      hint = s->media[h.index].broken  ? "Bozuk dosya"
             : s->media[h.index].audio ? "Dinlemek için tıkla"
                                       : "Sahneye veya özelliklere sürükle";
      break;
    case TOOL:
      hint = h.index == 0   ? "Seç ve taşı   ·   1"
             : h.index == 1 ? "Karo çiz   ·   2"
                            : "Çarpışma alanı çiz   ·   3";
      break;
    case VISIBLE:
      hint = "Göster veya gizle";
      break;
    case GRID:
      hint = "Izgarayı göster veya gizle";
      break;
    case CENTER:
      hint = "Kamerayı sıfırla   ·   F";
      break;
    case BACKDROP:
      hint = "Arka planı göster veya gizle";
      break;
    case COMMAND:
      if (h.index == MT_ECMD_LOAD_SCENE)
        hint = "Kaydı aç   ·   L";
      if (h.index == MT_ECMD_UNDO)
        hint = "Geri al   ·   Z";
      if (h.index == MT_ECMD_REDO)
        hint = "Yinele   ·   Y";
      break;
    default:
      break;
    }
    break;
  }
  label(s, bar.width - 287, bar.y + 14, 0, DIM, hint, 282);
  if (s->drag_asset >= 0)
    thumbnail(s, &s->media[s->drag_asset],
              area(s->mouse.x - 30, s->mouse.y - 30, 60, 60));
  return s->ok;
}
