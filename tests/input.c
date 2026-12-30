#include <mathot/mathot.h>
#include "check.h"

enum { JUMP, SPACE = 44, ENTER = 40 };

static MtInput *make_input(void) {
  MtInput *input = NULL;
  CHECK(mt_input_create(10, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind(input, ENTER, JUMP) == MT_SUCCESS);
  return input;
}

static void replay(unsigned frame_ns, MtStep steps[10]) {
  const MtKeyEvent events[] = {
      {1, SPACE, true},   {2, SPACE, false}, {11, ENTER, true},
      {12, ENTER, true},  {18, SPACE, true}, {21, ENTER, false},
      {33, SPACE, false}, {50, SPACE, true}, {50, SPACE, false},
      {50, ENTER, true},  {70, ENTER, false}};
  unsigned next = 0;
  unsigned count = 0;
  MtInput *input = make_input();
  for (unsigned time = 0; time < 100 + frame_ns; time += frame_ns) {
    unsigned now = time > 100 ? 100 : time;
    while (next < sizeof(events) / sizeof(events[0]) &&
           events[next].time_ns <= now) {
      CHECK(mt_input_push(input, events[next]) == MT_SUCCESS);
      ++next;
    }
    MtStep step;
    while (mt_input_step(input, now, &step)) {
      CHECK(count < 10);
      steps[count++] = step;
    }
  }
  CHECK(count == 10);
  mt_input_destroy(input);
}

int main(void) {
  MtInput *input = make_input();
  CHECK(mt_input_create(0, &input) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind(input, SPACE, JUMP + 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind(input, ENTER, MT_ACTIONS) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push(input, (MtKeyEvent){3, SPACE, true}) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){2, ENTER, true}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtStep step = {.end_ns = 99};
  CHECK(!mt_input_step(input, 9, &step) && step.end_ns == 99);
  for (unsigned i = 0; i < 3; ++i) {
    CHECK(mt_input_step(input, 30, &step));
    CHECK(step.actions[JUMP].presses == (i == 0));
    CHECK(step.actions[JUMP].held);
  }
  CHECK(!mt_input_step(input, 30, &step));
  for (unsigned i = 0; i < MT_INPUT_EVENTS; ++i)
    CHECK(mt_input_push(input, (MtKeyEvent){31, SPACE, i % 2 != 0}) ==
          MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){31, ENTER, false}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_input_step(input, 40, &step));
  CHECK(step.actions[JUMP].presses == MT_INPUT_EVENTS / 2);
  mt_input_destroy(input);

  MtStep fast[10], slow[10];
  replay(4, fast);
  replay(33, slow);
  const unsigned presses[] = {1, 1, 0, 0, 2, 0, 0, 0, 0, 0};
  const bool held[] = {false, true,  true,  false, true,
                       true,  false, false, false, false};
  for (unsigned i = 0; i < 10; ++i) {
    CHECK(fast[i].end_ns == slow[i].end_ns &&
          fast[i].end_ns == (i + 1) * UINT64_C(10));
    CHECK(fast[i].actions[JUMP].presses == presses[i]);
    CHECK(slow[i].actions[JUMP].presses == presses[i]);
    CHECK(fast[i].actions[JUMP].held == held[i]);
    CHECK(slow[i].actions[JUMP].held == held[i]);
  }

  /* 09.03: rebind, unbind, cakismali devir, tam kapasite ve geri yukleme. */
  MtInput *rb = NULL;
  CHECK(mt_input_create(10, &rb) == MT_SUCCESS);
  CHECK(mt_input_bind(rb, SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind(rb, ENTER, 1U) == MT_SUCCESS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){0U, 0U, JUMP}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, 0x80000001U, JUMP}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, 50U, MT_ACTIONS}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 0U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 0x80000001U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 999U) == MT_SUCCESS);

  /* Basili tus baska eyleme devredilirken held sayaci takili kalmamali. */
  CHECK(mt_input_push(rb, (MtKeyEvent){1, SPACE, true}) == MT_SUCCESS);
  CHECK(mt_input_push(rb, (MtKeyEvent){2, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 10, &step));
  CHECK(step.actions[JUMP].held && step.actions[1U].held);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, ENTER, JUMP}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 20, &step));
  CHECK(!step.actions[JUMP].held && !step.actions[1U].held);
  CHECK(mt_input_push(rb, (MtKeyEvent){21, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 30, &step));
  CHECK(step.actions[JUMP].held && step.actions[JUMP].presses == 1U &&
        !step.actions[1U].held);

  /* Tam kapasite (64) doluyken yeni tus reddedilir, yerinde rebind gecer. */
  for (unsigned k = 100U; k < 100U + (MT_BINDINGS - 1U); ++k)
    CHECK(mt_input_bind(rb, k, 2U) == MT_SUCCESS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){0U, 500U, 3U}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_input_get_bindings(rb, NULL, 0) == MT_BINDINGS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){ENTER, 500U, JUMP}) == MT_SUCCESS);
  MtKeyBinding saved[MT_BINDINGS];
  const size_t nsaved = mt_input_get_bindings(rb, saved, MT_BINDINGS);
  CHECK(nsaved == MT_BINDINGS);
  mt_input_destroy(rb);

  /* Baglari yeni MtInput ornegine yukle; eski tus etkisiz, yeni tus etkin. */
  MtInput *reloaded = NULL;
  CHECK(mt_input_create(10, &reloaded) == MT_SUCCESS);
  for (size_t i = 0; i < nsaved; ++i)
    CHECK(mt_input_bind(reloaded, saved[i].key, saved[i].action) == MT_SUCCESS);
  CHECK(mt_input_push(reloaded, (MtKeyEvent){1, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 10, &step));
  CHECK(!step.actions[JUMP].held && step.actions[JUMP].presses == 0U);
  CHECK(mt_input_push(reloaded, (MtKeyEvent){11, 500U, true}) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 20, &step));
  CHECK(step.actions[JUMP].held && step.actions[JUMP].presses == 1U);
  CHECK(mt_input_unbind(reloaded, 500U) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 30, &step));
  CHECK(!step.actions[JUMP].held);
  mt_input_destroy(reloaded);
  return 0;
}
