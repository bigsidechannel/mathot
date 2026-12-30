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

/** @brief VM and compiler capacity limits. */
enum {
  MT_VM_STACK_MAX = 128,     /**< Operand stack depth limit. */
  MT_VM_CALL_STACK_MAX = 32, /**< Call stack depth limit. */
  MT_VM_VARS_MAX = 32,       /**< Maximum variable slots. */
  MT_SCRIPT_MAX_CODE = 512,  /**< Maximum compiled instructions. */
  MT_SCRIPT_MAX_HOSTS = 32   /**< Maximum host C bindings. */
};

/** @brief Supported bytecode opcodes. */
typedef enum {
  MT_VM_HALT = 0,       /**< Stop execution and return top of stack. */
  MT_VM_PUSH = 1,       /**< Push immediate integer operand. */
  MT_VM_ADD = 2,        /**< Pop b, a; push a + b. */
  MT_VM_SUB = 3,        /**< Pop b, a; push a - b. */
  MT_VM_MUL = 4,        /**< Pop b, a; push a * b. */
  MT_VM_LOAD = 5,       /**< Push variable slot operand. */
  MT_VM_STORE = 6,      /**< Pop top into variable slot operand. */
  MT_VM_LT = 7,         /**< Pop b, a; push a < b. */
  MT_VM_JMP = 8,        /**< Unconditional jump to operand. */
  MT_VM_JZ = 9,         /**< Pop cond; jump to operand if zero. */
  MT_VM_DIV = 10,       /**< Pop b, a; push a / b (rejects b == 0). */
  MT_VM_MOD = 11,       /**< Pop b, a; push a % b (rejects b == 0). */
  MT_VM_EQ = 12,        /**< Pop b, a; push a == b. */
  MT_VM_NE = 13,        /**< Pop b, a; push a != b. */
  MT_VM_GT = 14,        /**< Pop b, a; push a > b. */
  MT_VM_LE = 15,        /**< Pop b, a; push a <= b. */
  MT_VM_GE = 16,        /**< Pop b, a; push a >= b. */
  MT_VM_AND = 17,       /**< Pop b, a; push logical AND. */
  MT_VM_OR = 18,        /**< Pop b, a; push logical OR. */
  MT_VM_NOT = 19,       /**< Logical NOT of top of stack. */
  MT_VM_NEG = 20,       /**< Arithmetic negation of top of stack. */
  MT_VM_CALL = 21,      /**< Push return PC and jump to operand. */
  MT_VM_RET = 22,       /**< Pop return PC and jump back. */
  MT_VM_HOST_CALL = 23, /**< Invoke host binding by index (operand). */
  MT_VM_DUP = 24,       /**< Duplicate top of stack. */
  MT_VM_POP = 25,       /**< Discard top of stack. */
} MtVmOp;

/** @brief Single bytecode instruction. */
typedef struct {
  MtVmOp op;       /**< Instruction opcode. */
  int64_t operand; /**< Immediate value, slot index, or jump target. */
} MtVmInstr;

/** @brief Host C callback invoked by MT_VM_HOST_CALL. */
typedef MtResult (*MtVmHostFn)(void *user_data, const int64_t *args,
                               size_t argc, int64_t *out_ret);

/** @brief Named host C binding exposed to Mathot Script. */
typedef struct {
  const char *name; /**< Identifier visible inside script source. */
  MtVmHostFn fn;    /**< C callback function pointer. */
  size_t arity;     /**< Expected argument count (0..16). */
} MtVmHostBinding;

/** @brief Optional execution context with host callbacks and initial variables.
 */
typedef struct {
  const MtVmHostBinding *hosts; /**< Array of host bindings (may be NULL). */
  size_t host_count;            /**< Number of host bindings. */
  void *user_data;              /**< Opaque pointer passed to host callbacks. */
  const int64_t *initial_vars;  /**< Optional initial variable values. */
  size_t initial_var_count;     /**< Number of initial variable values. */
} MtVmContext;

/** @brief VM output state after execution. */
typedef struct {
  int64_t vars[MT_VM_VARS_MAX]; /**< Final variable register values. */
  int64_t top;                  /**< Top of stack at halt (0 if empty). */
  size_t steps_executed;        /**< Number of bytecode steps executed. */
} MtVmResult;

/** @brief Compiled Mathot Script bytecode buffer. */
typedef struct {
  MtVmInstr code[MT_SCRIPT_MAX_CODE]; /**< Compiled bytecode instructions. */
  size_t length;                      /**< Number of emitted instructions. */
  char var_names[MT_VM_VARS_MAX][32]; /**< Variable symbol table. */
  size_t var_count;                   /**< Number of declared variables. */
} MtScriptBytecode;

/** @brief Content hash stamp for hot reload checks. */
typedef struct {
  uint64_t hash; /**< 64-bit FNV-1a content digest. */
  size_t size;   /**< File size in bytes. */
  bool valid;    /**< Whether an initial digest has been recorded. */
} MtFileStamp;

/** @brief Bytecode program slice and step budget. */
typedef struct {
  const MtVmInstr *code; /**< Pointer to instruction array. */
  size_t length;         /**< Instruction count. */
  size_t max_steps;      /**< Positive execution step limit. */
} MtVmProgram;

/** @brief Run bytecode program without host bindings. */
MtResult mt_vm_run(MtVmProgram program, MtVmResult *out);

/** @brief Run bytecode program with optional host callbacks and initial vars.
 */
MtResult mt_vm_run_ctx(MtVmProgram program, const MtVmContext *ctx,
                       MtVmResult *out);

/** @brief Compile Mathot Script source text into VM bytecode. */
MtResult mt_script_compile(const char *source, const MtVmHostBinding *hosts,
                           size_t host_count, MtScriptBytecode *out);

/** @brief Look up a variable slot index by name in compiled bytecode (-1 if
 * absent). */
int mt_script_find_var(const MtScriptBytecode *bc, const char *name);

/** @brief Compile and immediately execute Mathot Script source text. */
MtResult mt_script_eval(const char *source, const MtVmContext *ctx,
                        size_t max_steps, MtVmResult *out);

/** @brief Check whether a file's content changed since the previous stamp. */
MtResult mt_hotreload_check(const char *path, MtFileStamp *stamp,
                            bool *out_changed);

#endif
