#include "panels.h"
#include "widgets.h"
#include <math.h>

void panel_thumbnail_tex(Studio *s, MtTexture tex, float aspect, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!tex.id || aspect <= 0.0f) {
    studio_ui_icon_md(s, 13, r.x + (r.width - th->icon_md) * 0.5f,
                      r.y + (r.height - th->icon_md) * 0.5f, th->stop);
    return;
  }
  const float w = fminf(r.width, r.height * aspect), h = w / aspect;
  studio_ui_image(
      s, tex,
      studio_ui_area(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h),
      STUDIO_TEXTURE_NEUTRAL);
}

void panel_thumbnail(Studio *s, Media *m, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!m || m->broken || m->audio) {
    const bool is_audio = m && !m->broken && m->audio;
    studio_ui_icon_md(
        s, is_audio ? 14 : 13, r.x + (r.width - th->icon_md) * 0.5f,
        r.y + (r.height - th->icon_md) * 0.5f, is_audio ? th->focus : th->stop);
    return;
  }
  panel_thumbnail_tex(s, m->texture, m->aspect, r);
}

/** Oyun önizleme HUD kutusunu oyun sahnesi renkleriyle çizer (korunur). */
int panel_find_node_index(const MtEditorScene *scene, uint64_t id) {
  if (!id)
    return -1;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return (int)i;
  return -1;
}
