// Yalnız 1.0.0'da var olan genel arayüzü kullan. Aynı dosya iki kere derlenir.
#include <mathot/input.h>
#include <mathot/log.h>
#include <mathot/math2.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void expect(const char *operation, MtResult actual, int code,
                   const char *name) {
  const char *result = mt_result_name(actual);
  if (!result || (int)actual != code || strcmp(result, name) != 0) {
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    fprintf(stderr, "%s: expected %d %s, got %d %s\n", operation, code, name,
            (int)actual, result ? result : "NULL");
    exit(1);
  }
  printf("%s %d %s\n", operation, (int)actual, result);
}

static void invalid(const char *operation, MtResult actual) {
  expect(operation, actual, 1, "MT_ERROR_INVALID_ARGUMENT");
}

static void full(const char *operation, MtResult actual) {
  expect(operation, actual, 2, "MT_ERROR_OUT_OF_MEMORY");
}

int main(void) {
  expect("success", MT_SUCCESS, 0, "MT_SUCCESS");
  invalid("invalid", MT_ERROR_INVALID_ARGUMENT);
  full("memory", MT_ERROR_OUT_OF_MEMORY);
  expect("io", MT_ERROR_IO, 3, "MT_ERROR_IO");
  expect("internal", MT_ERROR_INTERNAL, 4, "MT_ERROR_INTERNAL");
  expect("unsupported", MT_ERROR_UNSUPPORTED, 5, "MT_ERROR_UNSUPPORTED");
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  expect("unknown", (MtResult)999, 999, "MT_ERROR_UNKNOWN");

  MtVec2 vector = {17, 23};
  invalid("zero", mt_vec2_normalize((MtVec2){0, 0}, &vector));
  invalid("nan", mt_vec2_normalize((MtVec2){NAN, 1}, &vector));
  invalid("null", mt_vec2_normalize((MtVec2){1, 0}, NULL));
  if (vector.x != 17 || vector.y != 23)
    return 2;

  MtInput *input = NULL;
  invalid("interval", mt_input_create(0, &input));
  if (input || mt_input_create(10, &input) != MT_SUCCESS)
    return 3;
  invalid("key", mt_input_bind(input, 0, 0));
  invalid("action", mt_input_bind(input, 1, MT_ACTIONS));
  for (unsigned i = 1; i <= MT_BINDINGS; ++i) {
    if (mt_input_bind(input, i, 0) != MT_SUCCESS)
      return 4;
  }
  invalid("conflict", mt_input_bind(input, 1, 1));
  full("bindings", mt_input_bind(input, MT_BINDINGS + 1, 0));
  expect("idempotent", mt_input_bind(input, 1, 0), 0, "MT_SUCCESS");

  const MtKeyEvent press = {.time_ns = 10, .key = 1, .down = true};
  for (unsigned i = 0; i < MT_INPUT_EVENTS; ++i) {
    if (mt_input_push(input, press) != MT_SUCCESS)
      return 5;
  }
  full("events", mt_input_push(input, press));
  MtStep step;
  if (!mt_input_step(input, 10, &step) || !step.actions[0].held ||
      step.actions[0].presses != 1 || step.actions[1].held)
    return 6;
  const MtKeyEvent release = {.time_ns = 20, .key = 1, .down = false};
  expect("recovery", mt_input_push(input, release), 0, "MT_SUCCESS");
  invalid("order", mt_input_push(input, press));
  if (!mt_input_step(input, 20, &step) || step.actions[0].held)
    return 7;
  mt_input_destroy(input);
  return 0;
}
