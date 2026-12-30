#include <mathot/runtime2d.h>
#include <math.h>
#include <string.h>

static bool finite_f(float v) { return isfinite(v) != 0; }
static bool finite_v2(MtVec2 v) { return finite_f(v.x) && finite_f(v.y); }

static float clamp_f(float v, float lo, float hi) {
  if (v < lo)
    return lo;
  if (v > hi)
    return hi;
  return v;
}

MtResult mt_camera2d_init(MtCamera2D *cam, MtVec2 viewport_size) {
  if (!cam || !finite_v2(viewport_size) || viewport_size.x <= 0.0f ||
      viewport_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *cam = (MtCamera2D){0};
  cam->viewport_size = viewport_size;
  cam->zoom = 1.0f;
  cam->follow_speed = 8.0f;
  cam->max_shake_px = 14.0f;
  cam->trauma_decay = 1.8f;
  return MT_SUCCESS;
}

MtResult mt_camera2d_set_bounds(MtCamera2D *cam, MtVec2 min_pt, MtVec2 max_pt) {
  if (!cam || !finite_v2(min_pt) || !finite_v2(max_pt) || min_pt.x > max_pt.x ||
      min_pt.y > max_pt.y) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  cam->bounds_min = min_pt;
  cam->bounds_max = max_pt;
  cam->use_bounds = true;
  return MT_SUCCESS;
}

MtResult mt_camera2d_add_trauma(MtCamera2D *cam, float amount) {
  if (!cam || !finite_f(amount) || amount < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  cam->trauma = clamp_f(cam->trauma + amount, 0.0f, 1.0f);
  return MT_SUCCESS;
}

MtResult mt_camera2d_update(MtCamera2D *cam, float dt_sec) {
  if (!cam || !finite_f(dt_sec) || dt_sec < 0.0f || !finite_f(cam->zoom) ||
      cam->zoom <= 0.0f || !finite_v2(cam->viewport_size) ||
      cam->viewport_size.x <= 0.0f || cam->viewport_size.y <= 0.0f ||
      !finite_v2(cam->position) || !finite_v2(cam->target) ||
      !finite_f(cam->follow_speed) || !finite_f(cam->max_shake_px) ||
      !finite_f(cam->trauma_decay) || !finite_f(cam->trauma) ||
      !finite_f(cam->shake_time)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  if (dt_sec > 0.0f) {
    const float speed = cam->follow_speed > 0.0f ? cam->follow_speed : 0.0f;
    if (speed > 0.0f) {
      const float alpha = 1.0f - expf(-speed * dt_sec);
      cam->position.x += (cam->target.x - cam->position.x) * alpha;
      cam->position.y += (cam->target.y - cam->position.y) * alpha;
    } else {
      cam->position = cam->target;
    }
  }

  if (cam->use_bounds) {
    const float half_w = (cam->viewport_size.x * 0.5f) / cam->zoom;
    const float half_h = (cam->viewport_size.y * 0.5f) / cam->zoom;
    const float min_x = cam->bounds_min.x + half_w;
    const float max_x = cam->bounds_max.x - half_w;
    const float min_y = cam->bounds_min.y + half_h;
    const float max_y = cam->bounds_max.y - half_h;
    if (min_x <= max_x) {
      cam->position.x = clamp_f(cam->position.x, min_x, max_x);
    } else {
      cam->position.x = (cam->bounds_min.x + cam->bounds_max.x) * 0.5f;
    }
    if (min_y <= max_y) {
      cam->position.y = clamp_f(cam->position.y, min_y, max_y);
    } else {
      cam->position.y = (cam->bounds_min.y + cam->bounds_max.y) * 0.5f;
    }
  }

  cam->shake_time += dt_sec;
  if (cam->trauma > 0.0f) {
    const float intensity = cam->trauma * cam->trauma * cam->max_shake_px;
    cam->shake_offset.x = sinf(cam->shake_time * 47.0f) * intensity;
    cam->shake_offset.y = cosf(cam->shake_time * 53.0f) * intensity;
    cam->trauma = clamp_f(cam->trauma - cam->trauma_decay * dt_sec, 0.0f, 1.0f);
  } else {
    cam->shake_offset = (MtVec2){0.0f, 0.0f};
  }
  return MT_SUCCESS;
}

MtVec2 mt_camera2d_world_to_screen(const MtCamera2D *cam, MtVec2 world) {
  if (!cam || !finite_f(cam->zoom) || cam->zoom <= 0.0f ||
      !finite_v2(cam->viewport_size) || !finite_v2(cam->position) ||
      !finite_v2(cam->shake_offset) || !finite_v2(world)) {
    return (MtVec2){0.0f, 0.0f};
  }
  const float cx = cam->viewport_size.x * 0.5f;
  const float cy = cam->viewport_size.y * 0.5f;
  return (MtVec2){
      (world.x - cam->position.x) * cam->zoom + cx + cam->shake_offset.x,
      (world.y - cam->position.y) * cam->zoom + cy + cam->shake_offset.y,
  };
}

MtVec2 mt_camera2d_screen_to_world(const MtCamera2D *cam, MtVec2 screen) {
  if (!cam || !finite_f(cam->zoom) || cam->zoom <= 0.0f ||
      !finite_v2(cam->viewport_size) || !finite_v2(cam->position) ||
      !finite_v2(cam->shake_offset) || !finite_v2(screen)) {
    return (MtVec2){0.0f, 0.0f};
  }
  const float cx = cam->viewport_size.x * 0.5f;
  const float cy = cam->viewport_size.y * 0.5f;
  return (MtVec2){
      (screen.x - cx - cam->shake_offset.x) / cam->zoom + cam->position.x,
      (screen.y - cy - cam->shake_offset.y) / cam->zoom + cam->position.y,
  };
}

MtResult mt_fade2d_start(MtFade2D *fade, bool fade_out, float duration_sec) {
  if (!fade || !finite_f(duration_sec) || duration_sec <= 0.0f)
    return MT_ERROR_INVALID_ARGUMENT;
  fade->duration = duration_sec;
  fade->elapsed = 0.0f;
  fade->direction = fade_out ? 1 : -1;
  fade->alpha = fade_out ? 0.0f : 1.0f;
  return MT_SUCCESS;
}

bool mt_fade2d_update(MtFade2D *fade, float dt_sec) {
  if (!fade || fade->direction == 0 || !finite_f(dt_sec) || dt_sec < 0.0f ||
      !finite_f(fade->duration) || fade->duration <= 0.0f ||
      !finite_f(fade->elapsed)) {
    return false;
  }
  fade->elapsed += dt_sec;
  const float t = clamp_f(fade->elapsed / fade->duration, 0.0f, 1.0f);
  fade->alpha = fade->direction > 0 ? t : (1.0f - t);
  if (t >= 1.0f) {
    fade->direction = 0;
    return false;
  }
  return true;
}

MtResult mt_cooldown2d_trigger(MtCooldownBank2D *bank, size_t index,
                               float duration_sec) {
  if (!bank || index >= MT_COOLDOWN_MAX || !finite_f(duration_sec) ||
      duration_sec < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  bank->remaining[index] = duration_sec;
  bank->duration[index] = duration_sec;
  return MT_SUCCESS;
}

void mt_cooldown2d_update(MtCooldownBank2D *bank, float dt_sec) {
  if (!bank || !finite_f(dt_sec) || dt_sec <= 0.0f)
    return;
  for (size_t i = 0; i < MT_COOLDOWN_MAX; ++i) {
    if (bank->remaining[i] > 0.0f) {
      bank->remaining[i] -= dt_sec;
      if (bank->remaining[i] < 0.0f)
        bank->remaining[i] = 0.0f;
    }
  }
}

bool mt_cooldown2d_ready(const MtCooldownBank2D *bank, size_t index) {
  if (!bank || index >= MT_COOLDOWN_MAX)
    return false;
  return bank->remaining[index] <= 0.0f;
}

float mt_cooldown2d_ratio(const MtCooldownBank2D *bank, size_t index) {
  if (!bank || index >= MT_COOLDOWN_MAX || bank->duration[index] <= 0.0f)
    return 0.0f;
  return clamp_f(bank->remaining[index] / bank->duration[index], 0.0f, 1.0f);
}

MtResult mt_fixed_loop2d_init(MtFixedLoop2D *loop, double fixed_dt,
                              double max_frame_dt) {
  if (!loop || !isfinite(fixed_dt) || !isfinite(max_frame_dt) ||
      fixed_dt <= 0.0 || max_frame_dt < fixed_dt) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *loop = (MtFixedLoop2D){0};
  loop->fixed_dt = fixed_dt;
  loop->max_frame_dt = max_frame_dt;
  return MT_SUCCESS;
}

MtResult mt_fixed_loop2d_begin(MtFixedLoop2D *loop, double frame_dt,
                               size_t *out_steps) {
  if (!loop || !out_steps || !isfinite(frame_dt) || frame_dt < 0.0 ||
      !isfinite(loop->fixed_dt) || !isfinite(loop->max_frame_dt) ||
      !isfinite(loop->accumulator) || loop->fixed_dt <= 0.0 ||
      loop->max_frame_dt < loop->fixed_dt || loop->accumulator < 0.0) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double clamped =
      frame_dt > loop->max_frame_dt ? loop->max_frame_dt : frame_dt;
  loop->accumulator += clamped;
  size_t steps = 0;
  while (loop->accumulator >= loop->fixed_dt) {
    loop->accumulator -= loop->fixed_dt;
    ++steps;
    ++loop->ticks;
  }
  float alpha = (float)(loop->accumulator / loop->fixed_dt);
  if (alpha < 0.0f)
    alpha = 0.0f;
  if (alpha >= 1.0f)
    alpha = nextafterf(1.0f, 0.0f);
  loop->alpha = alpha;
  *out_steps = steps;
  return MT_SUCCESS;
}
