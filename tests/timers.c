#include <mathot/mathot.h>
#include <stdio.h>

typedef struct {
  uint32_t oneshot_hits;
  uint32_t repeat_hits;
} TimerLog;

static void on_timer(uint32_t id, void *user_data) {
  TimerLog *log = (TimerLog *)user_data;
  if (id == 1U) {
    log->oneshot_hits += 1U;
  } else if (id == 2U) {
    log->repeat_hits += 1U;
  }
}

int main(void) {
  /* Tek seferlik ve yinelemeli zamanlayici */
  MtTimerScheduler sched = {0};
  mt_timer_scheduler_init(&sched);
  TimerLog log = {0};

  if (mt_timer_scheduler_add(&sched, (MtTimerSpec){1U, 0.5F, false, on_timer,
                                                   &log}) != MT_SUCCESS ||
      mt_timer_scheduler_add(&sched, (MtTimerSpec){2U, 0.25F, true, on_timer,
                                                   &log}) != MT_SUCCESS) {
    return 1;
  }
  uint32_t fired = 0U;
  if (mt_timer_scheduler_step(&sched, 0.6F, &fired) != MT_SUCCESS ||
      log.oneshot_hits != 1U || log.repeat_hits != 2U || fired != 3U ||
      sched.active_count != 1U) {
    fputs("timers: cizelgeleyici tetikleme sayisi hatali\n", stderr);
    return 2;
  }
  if (mt_timer_scheduler_cancel(&sched, 2U) != MT_SUCCESS ||
      sched.active_count != 0U) {
    return 3;
  }

  /* Cooldown sayaci */
  MtCooldown cd = {0};
  if (mt_cooldown_init(1.0F, &cd) != MT_SUCCESS || !mt_cooldown_ready(&cd)) {
    return 4;
  }
  if (!mt_cooldown_trigger(&cd) || mt_cooldown_ready(&cd) ||
      mt_cooldown_trigger(&cd)) {
    fputs("timers: cooldown tetikleme hatasi\n", stderr);
    return 5;
  }
  if (mt_cooldown_step(&cd, 0.5F) != MT_SUCCESS || mt_cooldown_ready(&cd)) {
    return 6;
  }
  if (mt_cooldown_step(&cd, 0.6F) != MT_SUCCESS || !mt_cooldown_ready(&cd)) {
    return 7;
  }
  return 0;
}
