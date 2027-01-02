#include <mathot/input.h>
#include <stdlib.h>

static const uint32_t MT_GAMEPAD_KEY_BASE = 0x80000000U;

typedef struct {
  uint32_t key;
  unsigned action;
  bool down;
} Binding;

typedef struct {
  uint32_t device_id;
  bool connected;
  uint32_t pressed_mask;
} GamepadSlot;

struct MtInput {
  uint64_t interval_ns;
  uint64_t end_ns;
  Binding bindings[MT_BINDINGS];
  unsigned bound;
  unsigned held[MT_ACTIONS];
  MtKeyEvent events[MT_INPUT_EVENTS];
  unsigned head;
  unsigned count;
  GamepadSlot gamepads[MT_GAMEPADS];
};

static bool gamepad_button_valid(MtGamepadButton button) {
  return button >= MT_PAD_SOUTH && button <= MT_PAD_DPAD_RIGHT;
}

static uint32_t gamepad_key_code(MtGamepadButton button) {
  return MT_GAMEPAD_KEY_BASE + (uint32_t)button;
}

static uint32_t gamepad_button_bit(MtGamepadButton button) {
  return 1U << (unsigned)(button - MT_PAD_SOUTH);
}

static GamepadSlot *find_gamepad(MtInput *input, uint32_t device_id) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i)
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id == device_id)
      return &input->gamepads[i];
  return NULL;
}

static const GamepadSlot *find_gamepad_const(const MtInput *input,
                                             uint32_t device_id) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i)
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id == device_id)
      return &input->gamepads[i];
  return NULL;
}

MtResult mt_input_create(uint64_t interval_ns, MtInput **out) {
  if (!interval_ns || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "create",
                   "Invalid interval or output");
  MtInput *input = calloc(1, sizeof(*input));
  if (!input)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "input", "create",
                   "Allocation failed");
  input->interval_ns = interval_ns;
  *out = input;
  return MT_SUCCESS;
}

void mt_input_destroy(MtInput *input) { free(input); }

static Binding *find_key(MtInput *input, uint32_t key) {
  for (unsigned i = 0; i < input->bound; ++i)
    if (input->bindings[i].key == key)
      return &input->bindings[i];
  return NULL;
}

static MtResult bind_internal(MtInput *input, uint32_t key, unsigned action) {
  if (!input || !key || action >= MT_ACTIONS)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                   "Invalid key or action");
  const Binding *current = find_key(input, key);
  if (current)
    return current->action == action
               ? MT_SUCCESS
               : MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                         "Key already bound");
  if (input->bound == MT_BINDINGS)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "input", "bind",
                   "Binding table full");
  input->bindings[input->bound++] = (Binding){key, action, false};
  return MT_SUCCESS;
}

MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action) {
  if (!input || !key || key >= MT_GAMEPAD_KEY_BASE || action >= MT_ACTIONS)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                   "Invalid key or action");
  return bind_internal(input, key, action);
}

MtResult mt_input_bind_key(MtInput *input, MtKey key, unsigned action) {
  if (!input || !mt_key_valid(key) || action >= MT_ACTIONS)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "bind_key",
                   "Invalid key or action");
  return bind_internal(input, mt_key_to_scancode(key), action);
}

MtResult mt_input_bind_gamepad(MtInput *input, MtGamepadButton button,
                               unsigned action) {
  if (!input || !gamepad_button_valid(button) || action >= MT_ACTIONS)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "bind_gamepad",
                   "Invalid gamepad button or action");
  return bind_internal(input, gamepad_key_code(button), action);
}

MtResult mt_input_gamepad_connect(MtInput *input, uint32_t device_id) {
  if (!input || !device_id)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "gamepad_connect",
                   "Invalid input or gamepad id");
  if (find_gamepad(input, device_id))
    return MT_SUCCESS;
  for (unsigned i = 0; i < MT_GAMEPADS; ++i) {
    if (!input->gamepads[i].connected) {
      input->gamepads[i] =
          (GamepadSlot){.device_id = device_id, .connected = true};
      return MT_SUCCESS;
    }
  }
  return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "input", "gamepad_connect",
                 "Gamepad table full");
}

bool mt_input_gamepad_connected(const MtInput *input, uint32_t device_id) {
  if (!input || !device_id)
    return false;
  return find_gamepad_const(input, device_id) != NULL;
}

static bool any_other_gamepad_holds(const MtInput *input, uint32_t ignore_id,
                                    uint32_t bit) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i) {
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id != ignore_id &&
        (input->gamepads[i].pressed_mask & bit) != 0)
      return true;
  }
  return false;
}

static MtResult push_internal(MtInput *input, MtKeyEvent event) {
  if (!input || !event.key)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                   "Invalid key or input");
  if (!find_key(input, event.key))
    return MT_SUCCESS;
  unsigned tail = (input->head + input->count) % MT_INPUT_EVENTS;
  if (input->count &&
      input->events[(tail + MT_INPUT_EVENTS - 1) % MT_INPUT_EVENTS].time_ns >
          event.time_ns)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                   "Events out of order");
  if (input->count == MT_INPUT_EVENTS)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "input", "push",
                   "Event queue full");
  input->events[tail] = event;
  input->count++;
  return MT_SUCCESS;
}

MtResult mt_input_push(MtInput *input, MtKeyEvent event) {
  if (!input || !event.key || event.key >= MT_GAMEPAD_KEY_BASE)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                   "Invalid key or input");
  return push_internal(input, event);
}

MtResult mt_input_push_key(MtInput *input, uint64_t time_ns, MtKey key,
                           bool down) {
  if (!input || !mt_key_valid(key))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push_key",
                   "Invalid key or input");
  return push_internal(input, (MtKeyEvent){.time_ns = time_ns,
                                           .key = mt_key_to_scancode(key),
                                           .down = down});
}

MtResult mt_input_push_gamepad(MtInput *input, MtGamepadEvent event) {
  if (!input || !event.device_id || !gamepad_button_valid(event.button))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push_gamepad",
                   "Invalid gamepad event");
  GamepadSlot *slot = find_gamepad(input, event.device_id);
  if (!slot)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "push_gamepad",
                   "Gamepad not connected");
  const uint32_t bit = gamepad_button_bit(event.button);
  const bool was_down = (slot->pressed_mask & bit) != 0;
  if (was_down == event.down)
    return MT_SUCCESS;

  const bool other_holds = any_other_gamepad_holds(input, event.device_id, bit);
  if (!other_holds) {
    const MtKeyEvent mapped = {
        .time_ns = event.time_ns,
        .key = gamepad_key_code(event.button),
        .down = event.down,
    };
    const MtResult res = push_internal(input, mapped);
    if (res != MT_SUCCESS)
      return res;
  }
  if (event.down)
    slot->pressed_mask |= bit;
  else
    slot->pressed_mask &= ~bit;
  return MT_SUCCESS;
}

MtResult mt_input_gamepad_disconnect(MtInput *input,
                                     MtGamepadDisconnect event) {
  if (!input || !event.device_id)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input",
                   "gamepad_disconnect", "Invalid input or gamepad id");
  GamepadSlot *slot = find_gamepad(input, event.device_id);
  if (!slot)
    return MT_ERROR_INVALID_ARGUMENT;

  for (int b = MT_PAD_SOUTH; b <= MT_PAD_DPAD_RIGHT; ++b) {
    const MtGamepadButton button = (MtGamepadButton)b;
    const uint32_t bit = gamepad_button_bit(button);
    if ((slot->pressed_mask & bit) == 0)
      continue;
    if (!any_other_gamepad_holds(input, event.device_id, bit)) {
      const MtKeyEvent release = {
          .time_ns = event.time_ns,
          .key = gamepad_key_code(button),
          .down = false,
      };
      const MtResult res = push_internal(input, release);
      if (res != MT_SUCCESS)
        return res;
    }
    slot->pressed_mask &= ~bit;
  }
  slot->connected = false;
  slot->device_id = 0;
  return MT_SUCCESS;
}

bool mt_input_step(MtInput *input, uint64_t elapsed_ns, MtStep *out) {
  if (!input || !out || elapsed_ns < input->end_ns ||
      elapsed_ns - input->end_ns < input->interval_ns)
    return false;
  input->end_ns += input->interval_ns;
  *out = (MtStep){.end_ns = input->end_ns};
  while (input->count && input->events[input->head].time_ns <= input->end_ns) {
    const MtKeyEvent event = input->events[input->head];
    input->head = (input->head + 1) % MT_INPUT_EVENTS;
    --input->count;
    Binding *binding = find_key(input, event.key);
    if (!binding || binding->down == event.down)
      continue;
    binding->down = event.down;
    // Aynı eyleme bağlı son tuş bırakılana kadar eylem etkin kalır.
    unsigned *held = &input->held[binding->action];
    if (event.down) {
      if ((*held)++ == 0)
        ++out->actions[binding->action].presses;
    } else {
      --*held;
    }
  }
  for (unsigned i = 0; i < MT_ACTIONS; ++i)
    out->actions[i].held = input->held[i] != 0;
  return true;
}

MtResult mt_input_unbind(MtInput *input, uint32_t key) {
  if (!input || !key || key >= MT_GAMEPAD_KEY_BASE)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "unbind",
                   "Invalid input or key");
  for (unsigned i = 0; i < input->bound; ++i) {
    if (input->bindings[i].key != key)
      continue;
    if (input->bindings[i].down && input->held[input->bindings[i].action] > 0)
      --input->held[input->bindings[i].action];
    for (unsigned j = i; j + 1 < input->bound; ++j)
      input->bindings[j] = input->bindings[j + 1];
    --input->bound;
    return MT_SUCCESS;
  }
  return MT_SUCCESS;
}

MtResult mt_input_rebind(MtInput *input, MtKeyRebind spec) {
  if (!input || !spec.new_key || spec.new_key >= MT_GAMEPAD_KEY_BASE ||
      spec.old_key >= MT_GAMEPAD_KEY_BASE || spec.action >= MT_ACTIONS)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "input", "rebind",
                   "Invalid rebind specification");
  const Binding *old_b =
      spec.old_key != 0U ? find_key(input, spec.old_key) : NULL;
  const Binding *new_b = find_key(input, spec.new_key);
  const bool has_old_for_action = old_b != NULL && old_b->action == spec.action;
  if (spec.old_key == spec.new_key && has_old_for_action)
    return MT_SUCCESS;
  if (!new_b && !has_old_for_action && input->bound == MT_BINDINGS)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "input", "rebind",
                   "Binding table full");
  if (has_old_for_action)
    (void)mt_input_unbind(input, spec.old_key);
  Binding *dst = find_key(input, spec.new_key);
  if (dst) {
    if (dst->action != spec.action) {
      if (dst->down && input->held[dst->action] > 0)
        --input->held[dst->action];
      dst->down = false;
      dst->action = spec.action;
    }
    return MT_SUCCESS;
  }
  input->bindings[input->bound++] = (Binding){spec.new_key, spec.action, false};
  return MT_SUCCESS;
}

size_t mt_input_get_bindings(const MtInput *input, MtKeyBinding *out,
                             size_t capacity) {
  if (!input)
    return 0;
  size_t total = 0;
  for (unsigned i = 0; i < input->bound; ++i) {
    if (input->bindings[i].key >= MT_GAMEPAD_KEY_BASE)
      continue;
    if (out && total < capacity) {
      out[total] = (MtKeyBinding){
          .key = input->bindings[i].key,
          .action = input->bindings[i].action,
      };
    }
    ++total;
  }
  return total;
}
