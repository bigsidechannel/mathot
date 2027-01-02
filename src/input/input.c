#include <math.h>
#include <mathot/input.h>
#include <stdlib.h>

static const uint32_t MT_GAMEPAD_KEY_BASE = 0x80000000U;
static const uint32_t MT_MOUSE_KEY_BASE = 0x90000000U;
static const uint32_t MT_AXIS_KEY_BASE = 0xA0000000U;
static const unsigned MT_AXIS_SLOTS = 12U;

typedef struct {
  uint32_t key;
  unsigned action;
  bool down;
  float axis_threshold;
} Binding;

typedef struct {
  uint32_t device_id;
  bool connected;
  uint32_t pressed_mask;
  uint32_t axis_active_mask;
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

static bool mouse_button_valid(MtMouseButton button) {
  return button >= MT_MOUSE_BUTTON_LEFT && button <= MT_MOUSE_BUTTON_X2;
}

static bool gamepad_axis_valid(MtGamepadAxis axis) {
  return axis >= MT_GAMEPAD_AXIS_LEFT_X &&
         axis <= MT_GAMEPAD_AXIS_RIGHT_TRIGGER;
}

static bool gamepad_axis_is_trigger(MtGamepadAxis axis) {
  return axis == MT_GAMEPAD_AXIS_LEFT_TRIGGER ||
         axis == MT_GAMEPAD_AXIS_RIGHT_TRIGGER;
}

static bool axis_direction_valid(MtGamepadAxis axis, MtAxisDirection dir) {
  if (dir != MT_AXIS_POSITIVE && dir != MT_AXIS_NEGATIVE)
    return false;
  if (gamepad_axis_is_trigger(axis) && dir == MT_AXIS_NEGATIVE)
    return false;
  return true;
}

static bool axis_threshold_valid(float threshold) {
  return isfinite(threshold) && threshold > 0.0f && threshold <= 1.0f;
}

static uint32_t gamepad_key_code(MtGamepadButton button) {
  return MT_GAMEPAD_KEY_BASE + (uint32_t)button;
}

static uint32_t mouse_key_code(MtMouseButton button) {
  return MT_MOUSE_KEY_BASE + (uint32_t)button;
}

static unsigned axis_slot_index(MtGamepadAxis axis, MtAxisDirection dir) {
  return (unsigned)(axis - MT_GAMEPAD_AXIS_LEFT_X) * 2U +
         (dir == MT_AXIS_POSITIVE ? 0U : 1U);
}

static uint32_t axis_key_code(MtGamepadAxis axis, MtAxisDirection dir) {
  return MT_AXIS_KEY_BASE + (uint32_t)axis_slot_index(axis, dir);
}

static uint32_t gamepad_button_bit(MtGamepadButton button) {
  return 1U << (unsigned)(button - MT_PAD_SOUTH);
}

static uint32_t axis_slot_bit(unsigned slot) { return 1U << slot; }

static bool binding_to_code(MtInputBinding binding, uint32_t *out_code,
                            float *out_threshold) {
  switch (binding.kind) {
  case MT_BINDING_KEY:
    if (!mt_key_valid(binding.key))
      return false;
    *out_code = mt_key_to_scancode(binding.key);
    *out_threshold = 0.0f;
    return true;
  case MT_BINDING_MOUSE_BUTTON:
    if (!mouse_button_valid(binding.mouse_button))
      return false;
    *out_code = mouse_key_code(binding.mouse_button);
    *out_threshold = 0.0f;
    return true;
  case MT_BINDING_GAMEPAD_BUTTON:
    if (!gamepad_button_valid(binding.gamepad_button))
      return false;
    *out_code = gamepad_key_code(binding.gamepad_button);
    *out_threshold = 0.0f;
    return true;
  case MT_BINDING_GAMEPAD_AXIS:
    if (!gamepad_axis_valid(binding.gamepad_axis) ||
        !axis_direction_valid(binding.gamepad_axis, binding.axis_direction) ||
        !axis_threshold_valid(binding.axis_threshold))
      return false;
    *out_code = axis_key_code(binding.gamepad_axis, binding.axis_direction);
    *out_threshold = binding.axis_threshold;
    return true;
  case MT_BINDING_NONE:
  default:
    return false;
  }
}

static bool code_to_binding(const Binding *b, MtInputBinding *out) {
  if (b->key < MT_GAMEPAD_KEY_BASE) {
    const MtKey key = mt_key_from_scancode(b->key);
    if (key == MT_KEY_UNKNOWN)
      return false;
    *out = mt_binding_key(key);
    return true;
  }
  if (b->key >= MT_GAMEPAD_KEY_BASE && b->key < MT_MOUSE_KEY_BASE) {
    const uint32_t raw = b->key - MT_GAMEPAD_KEY_BASE;
    if (raw < (uint32_t)MT_PAD_SOUTH || raw > (uint32_t)MT_PAD_DPAD_RIGHT)
      return false;
    *out = mt_binding_gamepad_button((MtGamepadButton)raw);
    return true;
  }
  if (b->key >= MT_MOUSE_KEY_BASE && b->key < MT_AXIS_KEY_BASE) {
    const uint32_t raw = b->key - MT_MOUSE_KEY_BASE;
    if (raw < (uint32_t)MT_MOUSE_BUTTON_LEFT ||
        raw > (uint32_t)MT_MOUSE_BUTTON_X2)
      return false;
    *out = mt_binding_mouse((MtMouseButton)raw);
    return true;
  }
  if (b->key >= MT_AXIS_KEY_BASE) {
    const uint32_t slot = b->key - MT_AXIS_KEY_BASE;
    if (slot >= MT_AXIS_SLOTS)
      return false;
    const MtGamepadAxis axis =
        (MtGamepadAxis)((unsigned)MT_GAMEPAD_AXIS_LEFT_X + (slot / 2U));
    const MtAxisDirection dir =
        (slot % 2U) == 0U ? MT_AXIS_POSITIVE : MT_AXIS_NEGATIVE;
    *out = mt_binding_gamepad_axis(axis, dir, b->axis_threshold);
    return true;
  }
  return false;
}

static GamepadSlot *find_gamepad(MtInput *input, uint32_t device_id) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i)
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id == device_id)
      return &input->gamepads[i];
  return nullptr;
}

static const GamepadSlot *find_gamepad_const(const MtInput *input,
                                             uint32_t device_id) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i)
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id == device_id)
      return &input->gamepads[i];
  return nullptr;
}

MtInputBinding mt_binding_key(MtKey key) {
  return (MtInputBinding){.kind = MT_BINDING_KEY, .key = key};
}

MtInputBinding mt_binding_mouse(MtMouseButton button) {
  return (MtInputBinding){.kind = MT_BINDING_MOUSE_BUTTON,
                          .mouse_button = button};
}

MtInputBinding mt_binding_gamepad_button(MtGamepadButton button) {
  return (MtInputBinding){.kind = MT_BINDING_GAMEPAD_BUTTON,
                          .gamepad_button = button};
}

MtInputBinding mt_binding_gamepad_axis(MtGamepadAxis axis,
                                       MtAxisDirection direction,
                                       float threshold) {
  return (MtInputBinding){.kind = MT_BINDING_GAMEPAD_AXIS,
                          .gamepad_axis = axis,
                          .axis_direction = direction,
                          .axis_threshold = threshold};
}

MtResult mt_input_create(uint64_t interval_ns, MtInput **out) {
  if (!interval_ns || !out)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "create",
                   "Invalid interval or output");
  MtInput *input = calloc(1, sizeof(*input));
  if (!input)
    return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "create",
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
  return nullptr;
}

static void clear_device_state_for_code(MtInput *input, uint32_t code) {
  if (code >= MT_AXIS_KEY_BASE && code - MT_AXIS_KEY_BASE < MT_AXIS_SLOTS) {
    const uint32_t bit = axis_slot_bit(code - MT_AXIS_KEY_BASE);
    for (unsigned i = 0; i < MT_GAMEPADS; ++i)
      input->gamepads[i].axis_active_mask &= ~bit;
  } else if (code >= MT_GAMEPAD_KEY_BASE && code < MT_MOUSE_KEY_BASE) {
    const uint32_t raw = code - MT_GAMEPAD_KEY_BASE;
    if (raw >= (uint32_t)MT_PAD_SOUTH && raw <= (uint32_t)MT_PAD_DPAD_RIGHT) {
      const uint32_t bit = gamepad_button_bit((MtGamepadButton)raw);
      for (unsigned i = 0; i < MT_GAMEPADS; ++i)
        input->gamepads[i].pressed_mask &= ~bit;
    }
  }
}

static void remove_binding_code(MtInput *input, uint32_t code) {
  for (unsigned i = 0; i < input->bound; ++i) {
    if (input->bindings[i].key != code)
      continue;
    if (input->bindings[i].down && input->held[input->bindings[i].action] > 0)
      --input->held[input->bindings[i].action];
    for (unsigned j = i; j + 1 < input->bound; ++j)
      input->bindings[j] = input->bindings[j + 1];
    --input->bound;
    clear_device_state_for_code(input, code);
    return;
  }
}

static MtResult bind_internal(MtInput *input, uint32_t key, unsigned action,
                              float axis_threshold) {
  if (!input || !key || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                   "Invalid key or action");
  const Binding *current = find_key(input, key);
  if (current) {
    if (current->action == action && current->axis_threshold == axis_threshold)
      return MT_SUCCESS;
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                   "Binding already exists with different target");
  }
  if (input->bound == MT_BINDINGS)
    return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "bind",
                   "Binding table full");
  input->bindings[input->bound++] = (Binding){.key = key,
                                              .action = action,
                                              .down = false,
                                              .axis_threshold = axis_threshold};
  return MT_SUCCESS;
}

MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action) {
  if (!input || !key || key >= MT_GAMEPAD_KEY_BASE || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind",
                   "Invalid key or action");
  return bind_internal(input, key, action, 0.0f);
}

MtResult mt_input_bind_key(MtInput *input, MtKey key, unsigned action) {
  if (!input || !mt_key_valid(key) || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind_key",
                   "Invalid key or action");
  return bind_internal(input, mt_key_to_scancode(key), action, 0.0f);
}

MtResult mt_input_bind_mouse(MtInput *input, MtMouseButton button,
                             unsigned action) {
  if (!input || !mouse_button_valid(button) || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind_mouse",
                   "Invalid mouse button or action");
  return bind_internal(input, mouse_key_code(button), action, 0.0f);
}

MtResult mt_input_bind_gamepad(MtInput *input, MtGamepadButton button,
                               unsigned action) {
  if (!input || !gamepad_button_valid(button) || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind_gamepad",
                   "Invalid gamepad button or action");
  return bind_internal(input, gamepad_key_code(button), action, 0.0f);
}

MtResult mt_input_bind_gamepad_axis(MtInput *input, MtGamepadAxis axis,
                                    MtAxisDirection direction, float threshold,
                                    unsigned action) {
  if (!input || !gamepad_axis_valid(axis) ||
      !axis_direction_valid(axis, direction) ||
      !axis_threshold_valid(threshold) || action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                   "bind_gamepad_axis",
                   "Invalid gamepad axis, direction, threshold, or action");
  return bind_internal(input, axis_key_code(axis, direction), action,
                       threshold);
}

MtResult mt_input_bind_action(MtInput *input, unsigned action,
                              MtInputBinding binding) {
  uint32_t code = 0U;
  float threshold = 0.0f;
  if (!input || action >= MT_ACTIONS ||
      !binding_to_code(binding, &code, &threshold))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "bind_action",
                   "Invalid input, action, or binding");
  return bind_internal(input, code, action, threshold);
}

MtResult mt_input_unbind_action(MtInput *input, MtInputBinding binding) {
  uint32_t code = 0U;
  float threshold = 0.0f;
  if (!input || !binding_to_code(binding, &code, &threshold))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "unbind_action",
                   "Invalid input or binding");
  remove_binding_code(input, code);
  return MT_SUCCESS;
}

MtResult mt_input_rebind_action(MtInput *input, MtActionRebind spec) {
  uint32_t new_code = 0U;
  float new_threshold = 0.0f;
  if (!input || spec.action >= MT_ACTIONS ||
      !binding_to_code(spec.new_binding, &new_code, &new_threshold))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "rebind_action",
                   "Invalid action or new binding");

  const bool has_old = spec.old_binding.kind != MT_BINDING_NONE;
  uint32_t old_code = 0U;
  float old_threshold = 0.0f;
  if (has_old) {
    if (!binding_to_code(spec.old_binding, &old_code, &old_threshold))
      return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                     "rebind_action", "Invalid old binding");
    const Binding *old_b = find_key(input, old_code);
    if (!old_b || old_b->action != spec.action)
      return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                     "rebind_action", "Old binding not bound to target action");
  }

  const Binding *existing_new = find_key(input, new_code);
  if (!has_old && !existing_new && input->bound == MT_BINDINGS)
    return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "rebind_action",
                   "Binding table full");

  if (has_old && old_code == new_code) {
    Binding *same = find_key(input, old_code);
    if (same && same->axis_threshold != new_threshold) {
      if (same->down && input->held[same->action] > 0)
        --input->held[same->action];
      same->down = false;
      same->axis_threshold = new_threshold;
      clear_device_state_for_code(input, old_code);
    }
    return MT_SUCCESS;
  }

  if (has_old)
    remove_binding_code(input, old_code);

  Binding *dst = find_key(input, new_code);
  if (dst) {
    const bool changed =
        dst->action != spec.action || dst->axis_threshold != new_threshold;
    if (changed) {
      if (dst->down && input->held[dst->action] > 0)
        --input->held[dst->action];
      dst->down = false;
      dst->action = spec.action;
      dst->axis_threshold = new_threshold;
      clear_device_state_for_code(input, new_code);
    }
    return MT_SUCCESS;
  }

  input->bindings[input->bound++] = (Binding){.key = new_code,
                                              .action = spec.action,
                                              .down = false,
                                              .axis_threshold = new_threshold};
  return MT_SUCCESS;
}

size_t mt_input_list_bindings(const MtInput *input, MtActionBinding *out,
                              size_t capacity) {
  if (!input)
    return 0;
  size_t total = 0;
  for (unsigned i = 0; i < input->bound; ++i) {
    MtInputBinding desc = {0};
    if (!code_to_binding(&input->bindings[i], &desc))
      continue;
    if (out && total < capacity) {
      out[total] = (MtActionBinding){
          .binding = desc,
          .action = input->bindings[i].action,
      };
    }
    ++total;
  }
  return total;
}

MtResult mt_input_gamepad_connect(MtInput *input, uint32_t device_id) {
  if (!input || !device_id)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                   "gamepad_connect", "Invalid input or gamepad id");
  if (find_gamepad(input, device_id))
    return MT_SUCCESS;
  for (unsigned i = 0; i < MT_GAMEPADS; ++i) {
    if (!input->gamepads[i].connected) {
      input->gamepads[i] =
          (GamepadSlot){.device_id = device_id, .connected = true};
      return MT_SUCCESS;
    }
  }
  return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "gamepad_connect",
                 "Gamepad table full");
}

bool mt_input_gamepad_connected(const MtInput *input, uint32_t device_id) {
  if (!input || !device_id)
    return false;
  return find_gamepad_const(input, device_id) != nullptr;
}

static bool any_other_gamepad_holds_button(const MtInput *input,
                                           uint32_t ignore_id, uint32_t bit) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i) {
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id != ignore_id &&
        (input->gamepads[i].pressed_mask & bit) != 0U)
      return true;
  }
  return false;
}

static bool any_other_gamepad_holds_axis(const MtInput *input,
                                         uint32_t ignore_id, uint32_t bit) {
  for (unsigned i = 0; i < MT_GAMEPADS; ++i) {
    if (input->gamepads[i].connected &&
        input->gamepads[i].device_id != ignore_id &&
        (input->gamepads[i].axis_active_mask & bit) != 0U)
      return true;
  }
  return false;
}

typedef struct {
  uint64_t time_ns;
  unsigned needed;
} QueueBatch;

static MtResult check_queue_for_batch(const MtInput *input, QueueBatch batch) {
  if (batch.needed == 0U)
    return MT_SUCCESS;
  if (input->count > 0U) {
    const unsigned last =
        (input->head + input->count - 1U) % (unsigned)MT_INPUT_EVENTS;
    if (input->events[last].time_ns > batch.time_ns)
      return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                     "Events out of order");
  }
  if (input->count + batch.needed > (unsigned)MT_INPUT_EVENTS)
    return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "push",
                   "Event queue full");
  return MT_SUCCESS;
}

static void enqueue_unchecked(MtInput *input, MtKeyEvent event) {
  const unsigned tail =
      (input->head + input->count) % (unsigned)MT_INPUT_EVENTS;
  input->events[tail] = event;
  ++input->count;
}

static MtResult push_internal(MtInput *input, MtKeyEvent event) {
  if (!input || !event.key)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                   "Invalid key or input");
  if (!find_key(input, event.key))
    return MT_SUCCESS;
  const MtResult check = check_queue_for_batch(
      input, (QueueBatch){.time_ns = event.time_ns, .needed = 1U});
  if (check != MT_SUCCESS)
    return check;
  enqueue_unchecked(input, event);
  return MT_SUCCESS;
}

MtResult mt_input_push(MtInput *input, MtKeyEvent event) {
  if (!input || !event.key || event.key >= MT_GAMEPAD_KEY_BASE)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push",
                   "Invalid key or input");
  return push_internal(input, event);
}

MtResult mt_input_push_key(MtInput *input, uint64_t time_ns, MtKey key,
                           bool down) {
  if (!input || !mt_key_valid(key))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push_key",
                   "Invalid key or input");
  return push_internal(input, (MtKeyEvent){.time_ns = time_ns,
                                           .key = mt_key_to_scancode(key),
                                           .down = down});
}

MtResult mt_input_push_mouse(MtInput *input, MtMouseButtonEvent event) {
  if (!input || !mouse_button_valid(event.button))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push_mouse",
                   "Invalid mouse button event");
  return push_internal(input, (MtKeyEvent){.time_ns = event.time_ns,
                                           .key = mouse_key_code(event.button),
                                           .down = event.down});
}

MtResult mt_input_push_gamepad(MtInput *input, MtGamepadEvent event) {
  if (!input || !event.device_id || !gamepad_button_valid(event.button))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push_gamepad",
                   "Invalid gamepad event");
  GamepadSlot *slot = find_gamepad(input, event.device_id);
  if (!slot)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "push_gamepad",
                   "Gamepad not connected");
  const uint32_t bit = gamepad_button_bit(event.button);
  const bool was_down = (slot->pressed_mask & bit) != 0U;
  if (was_down == event.down)
    return MT_SUCCESS;

  const bool other_holds =
      any_other_gamepad_holds_button(input, event.device_id, bit);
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

MtResult mt_input_push_gamepad_axis(MtInput *input, MtGamepadAxisEvent event) {
  if (!input || !event.device_id || !gamepad_axis_valid(event.axis) ||
      !isfinite(event.value) || event.value < -1.0f || event.value > 1.0f ||
      (gamepad_axis_is_trigger(event.axis) && event.value < 0.0f))
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                   "push_gamepad_axis", "Invalid gamepad axis event");
  GamepadSlot *slot = find_gamepad(input, event.device_id);
  if (!slot)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                   "push_gamepad_axis", "Gamepad not connected");

  const MtAxisDirection dirs[2] = {MT_AXIS_POSITIVE, MT_AXIS_NEGATIVE};
  const unsigned dir_count = gamepad_axis_is_trigger(event.axis) ? 1U : 2U;

  MtKeyEvent releases[2];
  MtKeyEvent presses[2];
  unsigned release_count = 0U;
  unsigned press_count = 0U;
  uint32_t next_mask = slot->axis_active_mask;

  for (unsigned i = 0; i < dir_count; ++i) {
    const MtAxisDirection dir = dirs[i];
    const unsigned idx = axis_slot_index(event.axis, dir);
    const uint32_t bit = axis_slot_bit(idx);
    const uint32_t code = axis_key_code(event.axis, dir);
    const Binding *binding = find_key(input, code);
    const bool was_down = (slot->axis_active_mask & bit) != 0U;
    bool now_down = false;
    if (binding) {
      now_down = dir == MT_AXIS_POSITIVE
                     ? (event.value >= binding->axis_threshold)
                     : (event.value <= -binding->axis_threshold);
    }
    if (was_down == now_down)
      continue;
    if (now_down)
      next_mask |= bit;
    else
      next_mask &= ~bit;
    if (binding && !any_other_gamepad_holds_axis(input, event.device_id, bit)) {
      const MtKeyEvent ev = {
          .time_ns = event.time_ns,
          .key = code,
          .down = now_down,
      };
      if (now_down)
        presses[press_count++] = ev;
      else
        releases[release_count++] = ev;
    }
  }

  const unsigned total = release_count + press_count;
  const MtResult check = check_queue_for_batch(
      input, (QueueBatch){.time_ns = event.time_ns, .needed = total});
  if (check != MT_SUCCESS)
    return check;

  for (unsigned i = 0; i < release_count; ++i)
    enqueue_unchecked(input, releases[i]);
  for (unsigned i = 0; i < press_count; ++i)
    enqueue_unchecked(input, presses[i]);
  slot->axis_active_mask = next_mask;
  return MT_SUCCESS;
}

MtResult mt_input_gamepad_disconnect(MtInput *input,
                                     MtGamepadDisconnect event) {
  if (!input || !event.device_id)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input",
                   "gamepad_disconnect", "Invalid input or gamepad id");
  GamepadSlot *slot = find_gamepad(input, event.device_id);
  if (!slot)
    return MT_ERROR_INVALID_ARGUMENT;

  MtKeyEvent releases[24];
  unsigned release_count = 0U;

  for (int b = MT_PAD_SOUTH; b <= MT_PAD_DPAD_RIGHT; ++b) {
    const MtGamepadButton button = (MtGamepadButton)b;
    const uint32_t bit = gamepad_button_bit(button);
    if ((slot->pressed_mask & bit) == 0U)
      continue;
    const uint32_t code = gamepad_key_code(button);
    if (find_key(input, code) &&
        !any_other_gamepad_holds_button(input, event.device_id, bit)) {
      releases[release_count++] = (MtKeyEvent){
          .time_ns = event.time_ns,
          .key = code,
          .down = false,
      };
    }
  }

  for (unsigned idx = 0U; idx < MT_AXIS_SLOTS; ++idx) {
    const uint32_t bit = axis_slot_bit(idx);
    if ((slot->axis_active_mask & bit) == 0U)
      continue;
    const uint32_t code = MT_AXIS_KEY_BASE + idx;
    if (find_key(input, code) &&
        !any_other_gamepad_holds_axis(input, event.device_id, bit)) {
      releases[release_count++] = (MtKeyEvent){
          .time_ns = event.time_ns,
          .key = code,
          .down = false,
      };
    }
  }

  const MtResult check = check_queue_for_batch(
      input, (QueueBatch){.time_ns = event.time_ns, .needed = release_count});
  if (check != MT_SUCCESS)
    return check;

  for (unsigned i = 0; i < release_count; ++i)
    enqueue_unchecked(input, releases[i]);
  slot->pressed_mask = 0U;
  slot->axis_active_mask = 0U;
  slot->connected = false;
  slot->device_id = 0U;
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
    input->head = (input->head + 1U) % (unsigned)MT_INPUT_EVENTS;
    --input->count;
    Binding *binding = find_key(input, event.key);
    if (!binding || binding->down == event.down)
      continue;
    binding->down = event.down;
    unsigned *held = &input->held[binding->action];
    if (event.down) {
      if ((*held)++ == 0U)
        ++out->actions[binding->action].presses;
    } else if (*held > 0U) {
      --*held;
    }
  }
  for (unsigned i = 0; i < MT_ACTIONS; ++i)
    out->actions[i].held = input->held[i] != 0U;
  return true;
}

MtResult mt_input_unbind(MtInput *input, uint32_t key) {
  if (!input || !key || key >= MT_GAMEPAD_KEY_BASE)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "unbind",
                   "Invalid input or key");
  remove_binding_code(input, key);
  return MT_SUCCESS;
}

MtResult mt_input_rebind(MtInput *input, MtKeyRebind spec) {
  if (!input || !spec.new_key || spec.new_key >= MT_GAMEPAD_KEY_BASE ||
      spec.old_key >= MT_GAMEPAD_KEY_BASE || spec.action >= MT_ACTIONS)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "input", "rebind",
                   "Invalid rebind specification");
  const Binding *old_b =
      spec.old_key != 0U ? find_key(input, spec.old_key) : nullptr;
  const Binding *new_b = find_key(input, spec.new_key);
  const bool has_old_for_action =
      old_b != nullptr && old_b->action == spec.action;
  if (spec.old_key == spec.new_key && has_old_for_action)
    return MT_SUCCESS;
  if (!new_b && !has_old_for_action && input->bound == MT_BINDINGS)
    return MT_FAIL(nullptr, MT_ERROR_OUT_OF_MEMORY, "input", "rebind",
                   "Binding table full");
  if (has_old_for_action)
    remove_binding_code(input, spec.old_key);
  Binding *dst = find_key(input, spec.new_key);
  if (dst) {
    if (dst->action != spec.action) {
      if (dst->down && input->held[dst->action] > 0U)
        --input->held[dst->action];
      dst->down = false;
      dst->action = spec.action;
    }
    return MT_SUCCESS;
  }
  input->bindings[input->bound++] =
      (Binding){.key = spec.new_key, .action = spec.action, .down = false};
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
