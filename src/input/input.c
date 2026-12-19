#include <mathot/input.h>
#include <stdlib.h>

typedef struct {
  uint32_t key;
  unsigned action;
  bool down;
} Binding;

struct MtInput {
  uint64_t interval_ns;
  uint64_t end_ns;
  Binding bindings[MT_BINDINGS];
  unsigned bound;
  unsigned held[MT_ACTIONS];
  MtKeyEvent events[MT_INPUT_EVENTS];
  unsigned head;
  unsigned count;
};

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

MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action) {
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

MtResult mt_input_push(MtInput *input, MtKeyEvent event) {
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
