#ifndef MATHOT_SCRIPT_VM_H
#define MATHOT_SCRIPT_VM_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file script_vm.h
 * @brief Sandboxed C23 bytecode VM, Mathot Script compiler, host C bindings,
 * and content-based hot reload.
 */

enum {
  MT_VM_STACK_MAX = 128,
  MT_VM_CALL_STACK_MAX = 32,
  MT_VM_VARS_MAX = 32,
  MT_SCRIPT_MAX_CODE = 512,
  MT_SCRIPT_MAX_HOSTS = 32
};

/** @brief Supported bytecode opcodes. */
typedef enum {
  MT_VM_HALT = 0,
  MT_VM_PUSH = 1,
  MT_VM_ADD = 2,
  MT_VM_SUB = 3,
  MT_VM_MUL = 4,
  MT_VM_LOAD = 5,
  MT_VM_STORE = 6,
  MT_VM_LT = 7,
  MT_VM_JMP = 8,
  MT_VM_JZ = 9,
  MT_VM_DIV = 10,
  MT_VM_MOD = 11,
  MT_VM_EQ = 12,
  MT_VM_NE = 13,
  MT_VM_GT = 14,
  MT_VM_LE = 15,
  MT_VM_GE = 16,
  MT_VM_AND = 17,
  MT_VM_OR = 18,
  MT_VM_NOT = 19,
  MT_VM_NEG = 20,
  MT_VM_CALL = 21,      /**< Push return PC and jump to operand. */
  MT_VM_RET = 22,       /**< Pop return PC and jump back. */
  MT_VM_HOST_CALL = 23, /**< Invoke host binding by index (operand). */
  MT_VM_DUP = 24,
  MT_VM_POP = 25,
} MtVmOp;

/** @brief Single bytecode instruction. */
typedef struct {
  MtVmOp op;
  int64_t operand;
} MtVmInstr;

/** @brief Host C callback invoked by MT_VM_HOST_CALL. */
typedef MtResult (*MtVmHostFn)(void *user_data, const int64_t *args,
                               size_t argc, int64_t *out_ret);

/** @brief Named host C binding exposed to Mathot Script. */
typedef struct {
  const char *name;
  MtVmHostFn fn;
  size_t arity;
} MtVmHostBinding;

/** @brief Optional execution context with host callbacks and initial variables. */
typedef struct {
  const MtVmHostBinding *hosts;
  size_t host_count;
  void *user_data;
  const int64_t *initial_vars;
  size_t initial_var_count;
} MtVmContext;

/** @brief VM output state after execution. */
typedef struct {
  int64_t vars[MT_VM_VARS_MAX];
  int64_t top;
  size_t steps_executed;
} MtVmResult;

/** @brief Compiled Mathot Script bytecode buffer. */
typedef struct {
  MtVmInstr code[MT_SCRIPT_MAX_CODE];
  size_t length;
  char var_names[MT_VM_VARS_MAX][32];
  size_t var_count;
} MtScriptBytecode;

/** @brief Content hash stamp for hot reload checks. */
typedef struct {
  uint64_t hash;
  size_t size;
  bool valid;
} MtFileStamp;

/** @brief Bytecode program slice and step budget. */
typedef struct {
  const MtVmInstr *code;
  size_t length;
  size_t max_steps;
} MtVmProgram;

/** @brief Run bytecode program without host bindings. */
MtResult mt_vm_run(MtVmProgram program, MtVmResult *out);

/** @brief Run bytecode program with optional host callbacks and initial vars. */
MtResult mt_vm_run_ctx(MtVmProgram program, const MtVmContext *ctx,
                       MtVmResult *out);

/** @brief Compile Mathot Script source text into VM bytecode.
 * Supports: `let`, assignments, `if/else`, `while`, `return`, arithmetic,
 * comparisons, logical ops, `//` comments, and registered host function calls.
 */
MtResult mt_script_compile(const char *source, const MtVmHostBinding *hosts,
                           size_t host_count, MtScriptBytecode *out);

/** @brief Look up a variable slot index by name in compiled bytecode (-1 if absent). */
int mt_script_find_var(const MtScriptBytecode *bc, const char *name);

/** @brief Compile and immediately execute Mathot Script source text. */
MtResult mt_script_eval(const char *source, const MtVmContext *ctx,
                        size_t max_steps, MtVmResult *out);

/** @brief Check whether a file's content changed since the previous stamp. */
MtResult mt_hotreload_check(const char *path, MtFileStamp *stamp,
                            bool *out_changed);

#endif
