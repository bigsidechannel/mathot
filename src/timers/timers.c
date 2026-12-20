#include <math.h>
#include <mathot/timers.h>

void mt_timer_scheduler_init(MtTimerScheduler *sched) {
  if (!sched) {
    return;
  }
  sched->active_count = 0U;
  for (uint32_t i = 0U; i < MT_SCHEDULER_MAX_TIMERS; ++i) {
    sched->slots[i].active = false;
    sched->slots[i].remaining = 0.0F;
  }
}

MtResult mt_timer_scheduler_add(MtTimerScheduler *sched, MtTimerSpec spec) {
  if (!sched || spec.id == 0U || !isfinite(spec.duration) ||
      spec.duration <= 0.0F || !spec.callback) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (uint32_t i = 0U; i < MT_SCHEDULER_MAX_TIMERS; ++i) {
    if (!sched->slots[i].active) {
      sched->slots[i] = (MtTimerSlot){
          .spec = spec,
          .remaining = spec.duration,
          .active = true,
      };
      sched->active_count += 1U;
      return MT_SUCCESS;
    }
  }
  return MT_ERROR_OUT_OF_MEMORY;
}

MtResult mt_timer_scheduler_cancel(MtTimerScheduler *sched, uint32_t timer_id) {
  if (!sched || timer_id == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (uint32_t i = 0U; i < MT_SCHEDULER_MAX_TIMERS; ++i) {
    if (sched->slots[i].active && sched->slots[i].spec.id == timer_id) {
      sched->slots[i].active = false;
      sched->slots[i].remaining = 0.0F;
      if (sched->active_count > 0U) {
        sched->active_count -= 1U;
      }
    }
  }
  return MT_SUCCESS;
}

MtResult mt_timer_scheduler_step(MtTimerScheduler *sched, float dt,
                                 uint32_t *out_fired) {
  if (!sched || !isfinite(dt) || dt < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint32_t fired = 0U;
  for (uint32_t i = 0U; i < MT_SCHEDULER_MAX_TIMERS; ++i) {
    MtTimerSlot *slot = &sched->slots[i];
    if (!slot->active) {
      continue;
    }
    slot->remaining -= dt;
    while (slot->active && slot->remaining <= 0.0F) {
      const MtTimerSpec spec = slot->spec;
      if (spec.repeating) {
        slot->remaining += spec.duration;
      } else {
        slot->active = false;
        slot->remaining = 0.0F;
        if (sched->active_count > 0U) {
          sched->active_count -= 1U;
        }
      }
      fired += 1U;
      spec.callback(spec.id, spec.user_data);
    }
  }
  if (out_fired) {
    *out_fired = fired;
  }
  return MT_SUCCESS;
}

MtResult mt_cooldown_init(float duration, MtCooldown *out) {
  if (!out || !isfinite(duration) || duration <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtCooldown){
      .duration = duration,
      .remaining = 0.0F,
  };
  return MT_SUCCESS;
}

bool mt_cooldown_ready(const MtCooldown *cd) {
  return cd && isfinite(cd->remaining) && cd->remaining <= 0.0F;
}

bool mt_cooldown_trigger(MtCooldown *cd) {
  if (!mt_cooldown_ready(cd) || !isfinite(cd->duration) ||
      cd->duration <= 0.0F) {
    return false;
  }
  cd->remaining = cd->duration;
  return true;
}

MtResult mt_cooldown_step(MtCooldown *cd, float dt) {
  if (!cd || !isfinite(dt) || dt < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (cd->remaining > 0.0F) {
    cd->remaining -= dt;
    if (cd->remaining < 0.0F) {
      cd->remaining = 0.0F;
    }
  }
  return MT_SUCCESS;
}
