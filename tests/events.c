#include <mathot/mathot.h>
#include <stdio.h>

typedef struct {
  int32_t sum;
  uint32_t count;
} TestCounter;

static void on_event(MtBusEvent event, void *user_data) {
  TestCounter *c = (TestCounter *)user_data;
  c->sum += event.i32_arg;
  c->count += 1U;
}

int main(void) {
  /* Pub/sub olay veri yolu */
  MtEventBus bus = {0};
  mt_event_bus_init(&bus);

  TestCounter specific = {0};
  TestCounter wildcard = {0};
  if (mt_event_bus_subscribe(
          &bus, (MtEventSubSpec){10U, on_event, &specific}) != MT_SUCCESS) {
    return 1;
  }
  if (mt_event_bus_subscribe(&bus, (MtEventSubSpec){MT_EVENT_TYPE_ANY, on_event,
                                                    &wildcard}) != MT_SUCCESS) {
    return 2;
  }
  if (mt_event_bus_publish(&bus, (MtBusEvent){10U, 1U, 7, 0.0F}) !=
          MT_SUCCESS ||
      mt_event_bus_publish(&bus, (MtBusEvent){20U, 2U, 3, 0.0F}) !=
          MT_SUCCESS) {
    return 3;
  }
  size_t dispatched = 0U;
  if (mt_event_bus_dispatch(&bus, &dispatched) != MT_SUCCESS ||
      dispatched != 2U || specific.count != 1U || specific.sum != 7 ||
      wildcard.count != 2U || wildcard.sum != 10) {
    fputs("events: olay dagitimi hatali\n", stderr);
    return 4;
  }

  /* Sonlu durum makinesi (FSM) */
  enum { ST_IDLE = 1, ST_RUN = 2, ST_JUMP = 3 };
  enum { TR_MOVE = 100, TR_JUMP = 101, TR_LAND = 102 };
  MtFsm fsm = {0};
  if (mt_fsm_init(ST_IDLE, &fsm) != MT_SUCCESS) {
    return 5;
  }
  if (mt_fsm_add_transition(
          &fsm, (MtFsmTransition){ST_IDLE, TR_MOVE, ST_RUN}) != MT_SUCCESS ||
      mt_fsm_add_transition(
          &fsm, (MtFsmTransition){ST_RUN, TR_JUMP, ST_JUMP}) != MT_SUCCESS ||
      mt_fsm_add_transition(
          &fsm, (MtFsmTransition){ST_JUMP, TR_LAND, ST_IDLE}) != MT_SUCCESS) {
    return 6;
  }
  bool changed = false;
  if (mt_fsm_trigger(&fsm, TR_LAND, &changed) != MT_SUCCESS || changed ||
      fsm.current_state != ST_IDLE) {
    return 7;
  }
  if (mt_fsm_trigger(&fsm, TR_MOVE, &changed) != MT_SUCCESS || !changed ||
      fsm.current_state != ST_RUN || fsm.previous_state != ST_IDLE) {
    return 8;
  }
  if (mt_fsm_trigger(&fsm, TR_JUMP, &changed) != MT_SUCCESS || !changed ||
      fsm.current_state != ST_JUMP || fsm.change_count != 2U) {
    return 9;
  }
  return 0;
}
