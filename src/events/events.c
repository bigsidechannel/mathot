#include <mathot/events.h>

void mt_event_bus_init(MtEventBus *bus) {
  if (!bus) {
    return;
  }
  bus->sub_count = 0U;
  bus->queue_count = 0U;
}

MtResult mt_event_bus_subscribe(MtEventBus *bus, MtEventSubSpec spec) {
  if (!bus || !spec.handler) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (bus->sub_count >= MT_EVENT_BUS_MAX_SUBS) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  bus->subs[bus->sub_count] = spec;
  bus->sub_count += 1U;
  return MT_SUCCESS;
}

MtResult mt_event_bus_publish(MtEventBus *bus, MtBusEvent event) {
  if (!bus || event.type == MT_EVENT_TYPE_ANY) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (bus->queue_count >= MT_EVENT_BUS_QUEUE_CAP) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  bus->queue[bus->queue_count] = event;
  bus->queue_count += 1U;
  return MT_SUCCESS;
}

MtResult mt_event_bus_dispatch(MtEventBus *bus, size_t *out_dispatched) {
  if (!bus) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtBusEvent snapshot[MT_EVENT_BUS_QUEUE_CAP];
  const uint32_t count = bus->queue_count;
  for (uint32_t i = 0U; i < count; ++i) {
    snapshot[i] = bus->queue[i];
  }
  bus->queue_count = 0U;

  for (uint32_t i = 0U; i < count; ++i) {
    const MtBusEvent ev = snapshot[i];
    for (uint32_t s = 0U; s < bus->sub_count; ++s) {
      const MtEventSubSpec sub = bus->subs[s];
      if (sub.event_type == MT_EVENT_TYPE_ANY || sub.event_type == ev.type) {
        sub.handler(ev, sub.user_data);
      }
    }
  }
  if (out_dispatched) {
    *out_dispatched = (size_t)count;
  }
  return MT_SUCCESS;
}

MtResult mt_fsm_init(uint32_t initial_state, MtFsm *out) {
  if (!out) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtFsm){
      .current_state = initial_state,
      .previous_state = initial_state,
      .transition_count = 0U,
      .change_count = 0U,
  };
  return MT_SUCCESS;
}

MtResult mt_fsm_add_transition(MtFsm *fsm, MtFsmTransition transition) {
  if (!fsm) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (fsm->transition_count >= MT_FSM_MAX_TRANSITIONS) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  fsm->transitions[fsm->transition_count] = transition;
  fsm->transition_count += 1U;
  return MT_SUCCESS;
}

MtResult mt_fsm_trigger(MtFsm *fsm, uint32_t trigger, bool *out_changed) {
  if (!fsm) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  bool changed = false;
  for (uint32_t i = 0U; i < fsm->transition_count; ++i) {
    const MtFsmTransition tr = fsm->transitions[i];
    if (tr.from_state == fsm->current_state && tr.trigger == trigger) {
      fsm->previous_state = fsm->current_state;
      fsm->current_state = tr.to_state;
      fsm->change_count += 1U;
      changed = true;
      break;
    }
  }
  if (out_changed) {
    *out_changed = changed;
  }
  return MT_SUCCESS;
}
