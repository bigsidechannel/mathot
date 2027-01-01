#ifndef MATHOT_SCRIPT2_AOT_H
#define MATHOT_SCRIPT2_AOT_H
#include "script2_ops.h"

/* Generated descriptors bind a program to its specialized execution function.
 */
typedef struct {
  const MtVm2Program *program;
  MtScriptSlice execute;
} MtScriptAot;
static inline MtResult mt_aot_resume(const MtScriptAot *aot, MtVm2State *vm,
                                     const MtVm2Context *ctx) {
  return mt_script2_run_resume(vm, aot->program, ctx, aot->execute);
}
static inline MtResult mt_aot_call(const MtScriptAot *aot, MtVm2State *vm,
                                   const MtVm2Context *ctx,
                                   MtVm2Sandbox sandbox, MtVm2CallSpec call) {
  return mt_script2_run_call(vm, aot->program, ctx, sandbox, call,
                             aot->execute);
}
static inline MtResult mt_aot_tick(const MtScriptAot *aot, MtVm2State *vm,
                                   const MtVm2Context *ctx,
                                   MtVm2TickInput tick) {
  return mt_script2_run_tick(vm, aot->program, ctx, tick, aot->execute);
}
static inline MtResult mt_aot_signal(const MtScriptAot *aot, MtVm2State *vm,
                                     const MtVm2Context *ctx, MtVm2Event event,
                                     bool *delivered) {
  return mt_script2_run_signal(vm, aot->program, ctx, event, delivered,
                               aot->execute);
}
#endif
