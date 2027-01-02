#ifndef MATHOT_SCRIPT_VM_H
#define MATHOT_SCRIPT_VM_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file script_vm.h
 * @brief Sandboxed C23 bytecode VM, Mathot Script compiler, host C bindings,
 * and content-based hot reload.
 *
 * The C23 SDK is the primary scripting path: embedders compile and run
 * Mathot Script 2.0 through the C23 API declared in this header
 * (mt_script2_compile, mt_script2_eval, mt_vm2_call, and the mt_vm2_*
 * runtime), with typed values, capability-gated host bindings, sandbox
 * quotas, coroutines, snapshots, and debugger metadata.
 *
 * The legacy stack-based bytecode VM (MtVmOp, MtVmProgram, mt_vm_run,
 * mt_vm_run_ctx, mt_script_compile, mt_script_eval) is kept for compatibility
 * and covers only 64-bit integer expressions and statements: arithmetic,
 * comparisons, logical operators, jumps, variable slots, internal subroutine
 * calls, and host C callbacks with fixed arity. It does not cover typed
 * values, fixed-point numbers, arrays, structs, strings, user functions with
 * parameters, coroutines, waits or events, capability-gated host access,
 * sandbox quotas, snapshots, or debugger stepping. mt_hotreload_check only
 * compares a file's FNV-1a content stamp and does not compile or reload
 * scripts.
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

/** @brief Capacity and binary format constants for register-based VM 2.0. */
enum : uint32_t {
  MT_VM2_REGS_MAX = 64U,       /**< Total register file slots. */
  MT_VM2_CALL_STACK_MAX = 32U, /**< Maximum hardware call frame slots. */
  MT_VM2_CODE_MAX = 1024U,     /**< Maximum 32-bit instructions per program. */
  MT_VM2_CONSTS_MAX = 128U,    /**< Maximum 64-bit constant pool entries. */
  MT_VM2_ARRAYS_MAX = 16U,     /**< Maximum live fixed-capacity arrays. */
  MT_VM2_ARRAY_LEN_MAX = 64U,  /**< Maximum element count per array. */
  MT_VM2_ARRAY_CELLS_MAX = 256U, /**< Total array element storage slots. */
  MT_VM2_STRINGS_MAX = 32U,      /**< Maximum interned event strings. */
  MT_VM2_STRING_LEN_MAX = 32U,   /**< Max bytes per string including NUL. */
  MT_VM2_HOSTS_MAX = 32U,        /**< Maximum host bindings in VM 2.0. */
  MT_VM2_HOST_ARITY_MAX = 16U,   /**< Maximum arguments per host binding. */
  MT_VM2_FUNCS_MAX = 16U,        /**< Maximum user functions tracked. */
  MT_VM2_BREAKPOINTS_MAX = 32U,  /**< Maximum source line breakpoints. */
  MT_VM2_LOCALS_MAX = 64U,       /**< Maximum debug local metadata entries. */
  MT_VM2_FIXED_SCALE = 1000000U, /**< Micro-fixed-point scale (1.0 == 1e6). */
  MT_VM2_SNAPSHOT_MAGIC = 0x324D564DU, /**< LE snapshot magic ('MVM2'). */
  MT_VM2_SNAPSHOT_VERSION = 1U,        /**< Snapshot wire format version. */
  MT_VM2_SNAPSHOT_MAX_BYTES = 4096U    /**< Upper bound for snapshot buffers. */
};

/** @brief Capability flags controlling host access inside the VM 2.0 sandbox.
 */
enum : uint32_t {
  MT_VM2_CAP_NONE = 0U,              /**< No host capabilities granted. */
  MT_VM2_CAP_WORLD_READ = 1U << 0U,  /**< Read-only gameplay state queries. */
  MT_VM2_CAP_WORLD_WRITE = 1U << 1U, /**< Gameplay state mutation callbacks. */
  MT_VM2_CAP_AUDIO = 1U << 2U,       /**< Audio playback and cue triggers. */
  MT_VM2_CAP_UI = 1U << 3U,          /**< HUD/UI prompt and update callbacks. */
  MT_VM2_CAP_FILESYSTEM = 1U << 4U,  /**< Host filesystem access (denied). */
  MT_VM2_CAP_NETWORK = 1U << 5U,     /**< Host network access (denied). */
  MT_VM2_CAP_PROCESS = 1U << 6U,     /**< Process/OS spawn access (denied). */
  /** Default safe gameplay mask. */
  MT_VM2_CAP_SAFE_GAMEPLAY = (MT_VM2_CAP_WORLD_READ | MT_VM2_CAP_WORLD_WRITE |
                              MT_VM2_CAP_AUDIO | MT_VM2_CAP_UI)
};

/** @brief Static type tags used by Mathot Script 2.0 and host signatures. */
typedef enum {
  MT_VM2_TYPE_INT = 0,   /**< Signed 64-bit integer. */
  MT_VM2_TYPE_BOOL = 1,  /**< Boolean value (0 or 1). */
  MT_VM2_TYPE_FIXED = 2, /**< Micro-fixed decimal (scale 1000000). */
  MT_VM2_TYPE_ARRAY = 3, /**< Fixed-capacity array handle. */
  MT_VM2_TYPE_STRUCT = 4 /**< Value-expanded flat struct variable. */
} MtVm2Type;

/** @brief Fixed-width 32-bit register VM 2.0 opcodes. */
typedef enum {
  MT_VM2_HALT = 0,         /**< Stop execution with result r[A]. */
  MT_VM2_LOAD_K = 1,       /**< r[A] = consts[Bx]. */
  MT_VM2_LOAD_I16 = 2,     /**< r[A] = sign-extended int16(Bx). */
  MT_VM2_MOV = 3,          /**< r[A] = r[B]. */
  MT_VM2_ADD = 4,          /**< r[A] = r[B] + r[C] (checked). */
  MT_VM2_SUB = 5,          /**< r[A] = r[B] - r[C] (checked). */
  MT_VM2_MUL = 6,          /**< r[A] = r[B] * r[C] (checked). */
  MT_VM2_DIV = 7,          /**< r[A] = r[B] / r[C] (checked). */
  MT_VM2_MOD = 8,          /**< r[A] = r[B] % r[C] (checked). */
  MT_VM2_NEG = 9,          /**< r[A] = -r[B] (checked). */
  MT_VM2_FMUL = 10,        /**< r[A] = fixed_mul(r[B], r[C]). */
  MT_VM2_FDIV = 11,        /**< r[A] = fixed_div(r[B], r[C]). */
  MT_VM2_ITOF = 12,        /**< r[A] = int_to_fixed(r[B]). */
  MT_VM2_FTOI = 13,        /**< r[A] = fixed_to_int(r[B]). */
  MT_VM2_EQ = 14,          /**< r[A] = (r[B] == r[C]). */
  MT_VM2_NE = 15,          /**< r[A] = (r[B] != r[C]). */
  MT_VM2_LT = 16,          /**< r[A] = (r[B] < r[C]). */
  MT_VM2_LE = 17,          /**< r[A] = (r[B] <= r[C]). */
  MT_VM2_GT = 18,          /**< r[A] = (r[B] > r[C]). */
  MT_VM2_GE = 19,          /**< r[A] = (r[B] >= r[C]). */
  MT_VM2_AND = 20,         /**< r[A] = (r[B] != 0 && r[C] != 0). */
  MT_VM2_OR = 21,          /**< r[A] = (r[B] != 0 || r[C] != 0). */
  MT_VM2_NOT = 22,         /**< r[A] = (r[B] == 0). */
  MT_VM2_JMP = 23,         /**< Unconditional jump to pc = Bx. */
  MT_VM2_JZ = 24,          /**< Jump to pc = Bx if r[A] == 0. */
  MT_VM2_JNZ = 25,         /**< Jump to pc = Bx if r[A] != 0. */
  MT_VM2_CALL = 26,        /**< Call pc = Bx with register window at A. */
  MT_VM2_RET = 27,         /**< Return r[A] into caller frame ret_reg. */
  MT_VM2_ARR_NEW = 28,     /**< Allocate fixed array of length Bx into r[A]. */
  MT_VM2_ARR_GET = 29,     /**< r[A] = array[r[B]][r[C]]. */
  MT_VM2_ARR_SET = 30,     /**< array[r[A]][r[B]] = r[C]. */
  MT_VM2_ARR_LEN = 31,     /**< r[A] = len(array[r[B]]). */
  MT_VM2_HOST_CALL = 32,   /**< Call host B with C args at r[A..A+C-1]. */
  MT_VM2_YIELD = 33,       /**< Suspend coroutine with yield_value = r[A]. */
  MT_VM2_WAIT_FRAMES = 34, /**< Suspend coroutine for r[A] frames. */
  MT_VM2_WAIT_US = 35,     /**< Suspend coroutine for r[A] microseconds. */
  MT_VM2_AWAIT_EVENT = 36, /**< Wait for strings[Bx]; store payload in r[A]. */
  MT_VM2_OP_INVALID = 255  /**< Sentinel returned by decoders for bad words. */
} MtVm2Op;

/** @brief Coroutine execution status of an MtVm2State instance. */
typedef enum {
  MT_VM2_STATUS_READY = 0,       /**< Initialized and ready to execute. */
  MT_VM2_STATUS_YIELDED = 1,     /**< Suspended by MT_VM2_YIELD. */
  MT_VM2_STATUS_WAIT_FRAMES = 2, /**< Suspended by MT_VM2_WAIT_FRAMES. */
  MT_VM2_STATUS_WAIT_TIME = 3,   /**< Suspended by MT_VM2_WAIT_US. */
  MT_VM2_STATUS_WAIT_EVENT = 4,  /**< Suspended by MT_VM2_AWAIT_EVENT. */
  MT_VM2_STATUS_FINISHED = 5,    /**< Terminated cleanly via MT_VM2_HALT. */
  MT_VM2_STATUS_FAULTED = 6      /**< Stopped due to a sandbox/runtime fault. */
} MtVm2Status;

/** @brief Runtime or sandbox fault reason recorded on MT_VM2_STATUS_FAULTED. */
typedef enum {
  MT_VM2_FAULT_NONE = 0,              /**< No fault recorded. */
  MT_VM2_FAULT_STEP_BUDGET = 1,       /**< Per-resume or total step exceeded. */
  MT_VM2_FAULT_CALL_DEPTH = 2,        /**< Call stack or window exhausted. */
  MT_VM2_FAULT_HOST_CALL_BUDGET = 3,  /**< Host call quota exceeded. */
  MT_VM2_FAULT_CAPABILITY_DENIED = 4, /**< Required host capability denied. */
  MT_VM2_FAULT_ARRAY_QUOTA = 5,       /**< Array count or cell quota hit. */
  MT_VM2_FAULT_OUT_OF_BOUNDS = 6,     /**< Bad register, jump, or array idx. */
  MT_VM2_FAULT_ARITHMETIC = 7,        /**< Overflow, INT64_MIN, or div by 0. */
  MT_VM2_FAULT_INVALID_OPCODE = 8,    /**< Unknown or invalid opcode byte. */
  MT_VM2_FAULT_INVALID_WAIT = 9,      /**< Negative or overflowing wait arg. */
  MT_VM2_FAULT_HOST_ERROR = 10        /**< Host callback returned an error. */
} MtVm2Fault;

/** @brief Decoded ABC-format 32-bit VM 2.0 instruction. */
typedef struct {
  MtVm2Op op; /**< Instruction opcode. */
  uint8_t a;  /**< Register operand A. */
  uint8_t b;  /**< Register or host index operand B. */
  uint8_t c;  /**< Register or arity operand C. */
} MtVm2InstrAbc;

/** @brief Decoded ABx-format 32-bit VM 2.0 instruction. */
typedef struct {
  MtVm2Op op;  /**< Instruction opcode. */
  uint8_t a;   /**< Register operand A. */
  uint16_t bx; /**< Unsigned 16-bit immediate, index, or jump target. */
} MtVm2InstrAbx;

/** @brief Capability-gated typed host C binding for VM 2.0. */
typedef struct {
  const char *name;             /**< Identifier visible inside scripts. */
  MtVmHostFn fn;                /**< Host C callback pointer. */
  size_t arity;                 /**< Expected argument count (0..16). */
  uint32_t required_caps;       /**< Bitmask of required MT_VM2_CAP_* flags. */
  MtVm2Type return_type;        /**< Static scalar return type. */
  const MtVm2Type *param_types; /**< Optional array of arity scalar types. */
} MtVm2HostBinding;

/** @brief Host binding table and opaque user pointer for VM 2.0 calls. */
typedef struct {
  const MtVm2HostBinding *hosts; /**< Host binding array (may be NULL). */
  size_t host_count;             /**< Number of host bindings. */
  void *user_data;               /**< Opaque pointer passed to callbacks. */
} MtVm2Context;

/** @brief Deterministic sandbox quotas and capability mask for VM 2.0. */
typedef struct {
  size_t max_steps_per_resume; /**< Max instructions per resume/tick call. */
  size_t max_total_steps;      /**< Lifetime step cap (0 = unlimited). */
  uint32_t max_call_depth;     /**< Max nested call frames (1..32). */
  uint32_t max_host_calls;     /**< Max host calls (0 = unlimited). */
  uint32_t max_arrays;         /**< Max allocated arrays (0..16). */
  uint32_t max_array_cells;    /**< Max total array cells (0..256). */
  uint32_t allowed_caps;       /**< Granted MT_VM2_CAP_* bitmask. */
} MtVm2Sandbox;

/** @brief Symbol table entry for a compiled Mathot Script 2.0 variable. */
typedef struct {
  char name[32];     /**< NUL-terminated variable identifier. */
  MtVm2Type type;    /**< Declared or inferred variable type. */
  uint8_t reg;       /**< Base register index in top-level frame. */
  uint8_t struct_id; /**< Struct type index when type == STRUCT. */
  uint8_t elem_type; /**< Element MtVm2Type when type == ARRAY. */
} MtVm2VarInfo;

/** @brief Debug metadata for a compiled Mathot Script 2.0 function. */
typedef struct {
  char name[32];       /**< NUL-terminated function identifier. */
  uint16_t entry_pc;   /**< First instruction index of the function body. */
  uint16_t end_pc;     /**< Exclusive end instruction index of the body. */
  uint32_t decl_line;  /**< 1-based declaration line number. */
  uint8_t param_count; /**< Number of declared parameters. */
  MtVm2Type param_types[8]; /**< Static scalar parameter types (0..7). */
  MtVm2Type return_type;    /**< Static scalar return type. */
} MtVm2FuncInfo;

/** @brief Debug metadata for a top-level or function-scoped local variable. */
typedef struct {
  char name[32];      /**< NUL-terminated local variable identifier. */
  MtVm2Type type;     /**< Static variable type tag. */
  uint8_t reg;        /**< Frame-relative register slot index. */
  uint8_t func_index; /**< Function index, or 0xFFU for top-level scope. */
  uint8_t elem_type;  /**< Element MtVm2Type when type == ARRAY. */
} MtVm2LocalInfo;

/** @brief Execution stepping modes supported by mt_vm2_debug_step. */
typedef enum {
  MT_VM2_STEP_CONTINUE = 0, /**< Run until breakpoint, suspend, or finish. */
  MT_VM2_STEP_INTO = 1,     /**< Stop on next source line or nested call. */
  MT_VM2_STEP_OVER = 2,     /**< Stop on next line in same or outer frame. */
  MT_VM2_STEP_OUT = 3       /**< Stop after returning from current frame. */
} MtVm2StepMode;

/** @brief Breakpoint table and step mode for mt_vm2_debug_step. */
typedef struct {
  uint32_t lines[MT_VM2_BREAKPOINTS_MAX]; /**< 1-based breakpoint line list. */
  size_t count;       /**< Active entries in lines (0..32). */
  MtVm2StepMode mode; /**< Requested debug step mode. */
} MtVm2DebugSpec;

/** @brief Stop location and reason reported by mt_vm2_debug_step. */
typedef struct {
  bool hit_breakpoint; /**< True when stopped on a matching breakpoint. */
  bool stepped;        /**< True when stopped by a step command. */
  uint32_t line;       /**< 1-based source line at stop (0 if synthetic). */
  uint32_t pc;         /**< Instruction index at stop or fault site. */
} MtVm2DebugStop;

/** @brief Snapshot of one call stack frame for debugger display. */
typedef struct {
  char name[32];    /**< Function name or "<main>". */
  uint32_t line;    /**< 1-based source line inside this frame. */
  uint32_t pc;      /**< Instruction index inside this frame. */
  uint8_t reg_base; /**< Absolute register base offset of this frame. */
  uint8_t func_idx; /**< Function index, or 0xFFU for top-level scope. */
} MtVm2StackFrame;

/** @brief Live value watch entry returned by mt_vm2_debug_locals. */
typedef struct {
  int64_t value;  /**< Current register value (or array handle/first field). */
  MtVm2Type type; /**< Static variable type tag. */
  uint8_t reg;    /**< Frame-relative register slot index. */
  char name[32];  /**< NUL-terminated variable identifier. */
} MtVm2VarWatch;

/** @brief Immutable compiled VM 2.0 bytecode program and constant pools. */
typedef struct {
  uint32_t code[MT_VM2_CODE_MAX];    /**< 32-bit encoded instruction words. */
  size_t length;                     /**< Number of emitted instructions. */
  int64_t consts[MT_VM2_CONSTS_MAX]; /**< 64-bit constant pool entries. */
  size_t const_count;                /**< Number of constant entries. */
  char strings[MT_VM2_STRINGS_MAX]
              [MT_VM2_STRING_LEN_MAX];  /**< Interned event string literals. */
  size_t string_count;                  /**< Number of interned strings. */
  MtVm2VarInfo vars[MT_VM2_REGS_MAX];   /**< Top-level variable symbol table. */
  size_t var_count;                     /**< Number of symbol table entries. */
  uint64_t program_hash;                /**< FNV-1a digest set by finalize. */
  uint32_t code_lines[MT_VM2_CODE_MAX]; /**< 1-based line per instruction. */
  MtVm2FuncInfo funcs[MT_VM2_FUNCS_MAX]; /**< Compiled function debug table. */
  size_t func_count;                     /**< Number of entries in funcs. */
  MtVm2LocalInfo locals[MT_VM2_LOCALS_MAX]; /**< Scoped local debug table. */
  size_t local_count;                       /**< Number of entries in locals. */
} MtVm2Program;

/** @brief Active call frame stored inside MtVm2State. */
typedef struct {
  uint16_t return_pc; /**< Caller instruction index to resume at. */
  uint8_t prev_base;  /**< Caller register window base offset. */
  uint8_t ret_reg;    /**< Absolute register slot receiving return value. */
} MtVm2CallFrame;

/** @brief Allocation descriptor for a fixed-capacity array in VM 2.0. */
typedef struct {
  uint16_t offset; /**< Starting slot in MtVm2State::array_cells. */
  uint16_t length; /**< Element count of the array. */
} MtVm2ArrayDesc;

/** @brief Pointer-free POD runtime state for rollback-safe VM 2.0 execution. */
typedef struct {
  uint64_t program_hash;          /**< Bound finalized program hash. */
  MtVm2Sandbox sandbox;           /**< Active sandbox limits and caps. */
  MtVm2Status status;             /**< Current execution/coroutine status. */
  MtVm2Fault fault;               /**< Last fault code when faulted. */
  uint32_t pc;                    /**< Next instruction index to execute. */
  uint8_t reg_base;               /**< Active register window base index. */
  uint8_t call_depth;             /**< Current nested call frame count. */
  uint8_t array_count;            /**< Number of live arrays. */
  uint16_t array_cells_used;      /**< Consumed array cell storage slots. */
  uint8_t wait_event_index;       /**< Awaited string index in program. */
  uint8_t wait_event_dst_reg;     /**< Absolute register for event payload. */
  uint64_t wait_frames_remaining; /**< Remaining frames for WAIT_FRAMES. */
  uint64_t wait_ns_remaining;     /**< Remaining nanoseconds for WAIT_TIME. */
  uint64_t wait_event_hash;       /**< FNV-1a hash of awaited event name. */
  int64_t result;                /**< Return value on MT_VM2_STATUS_FINISHED. */
  int64_t yield_value;           /**< Payload value on MT_VM2_STATUS_YIELDED. */
  size_t last_resume_steps;      /**< Steps run in the latest slice call. */
  size_t total_steps;            /**< Lifetime instructions executed. */
  uint64_t total_host_calls;     /**< Lifetime host callbacks invoked. */
  int64_t regs[MT_VM2_REGS_MAX]; /**< Flat register file. */
  MtVm2CallFrame call_frames[MT_VM2_CALL_STACK_MAX]; /**< Active call frames. */
  MtVm2ArrayDesc arrays[MT_VM2_ARRAYS_MAX];          /**< Array descriptors. */
  int64_t array_cells[MT_VM2_ARRAY_CELLS_MAX]; /**< Contiguous array storage. */
} MtVm2State;

/** @brief Frame and elapsed nanosecond advance passed to mt_vm2_tick. */
typedef struct {
  uint64_t frames;   /**< Discrete simulation frames elapsed. */
  uint64_t delta_ns; /**< Deterministic elapsed time in nanoseconds. */
} MtVm2TickInput;

/** @brief Named event signal and integer payload for mt_vm2_signal. */
typedef struct {
  const char *name; /**< NUL-terminated non-empty event identifier. */
  int64_t payload;  /**< Integer payload delivered to await_event caller. */
} MtVm2Event;

/** @brief Source location and diagnostic message from mt_script2_compile. */
typedef struct {
  uint32_t line;    /**< 1-based source line of the error (0 if none). */
  uint32_t column;  /**< 1-based source column of the error (0 if none). */
  char message[96]; /**< NUL-terminated human-readable error message. */
} MtScript2Error;

/** @brief Arguments and optional type tags for invoking a Script 2.0 function.
 */
typedef struct {
  const char *name;           /**< Non-empty compiled function identifier. */
  const int64_t *args;        /**< Argument values (NULL if arg_count == 0). */
  const MtVm2Type *arg_types; /**< Optional types verified against signature. */
  size_t arg_count; /**< Argument count (matches param_count, 0..8). */
} MtVm2CallSpec;

/**
 * @brief Packs an ABC-format instruction into a 32-bit word.
 * @param instr Instruction fields to encode.
 * @return Encoded 32-bit instruction word.
 */
uint32_t mt_vm2_encode_abc(MtVm2InstrAbc instr);

/**
 * @brief Packs an ABx-format instruction into a 32-bit word.
 * @param instr Instruction fields to encode.
 * @return Encoded 32-bit instruction word.
 */
uint32_t mt_vm2_encode_abx(MtVm2InstrAbx instr);

/**
 * @brief Decodes a 32-bit word into ABC instruction fields.
 * Unknown opcode bytes decode to MT_VM2_OP_INVALID.
 * @param word Encoded 32-bit instruction word.
 * @return Decoded ABC instruction.
 */
MtVm2InstrAbc mt_vm2_decode_abc(uint32_t word);

/**
 * @brief Decodes a 32-bit word into ABx instruction fields.
 * Unknown opcode bytes decode to MT_VM2_OP_INVALID.
 * @param word Encoded 32-bit instruction word.
 * @return Decoded ABx instruction.
 */
MtVm2InstrAbx mt_vm2_decode_abx(uint32_t word);

/**
 * @brief Returns the default gameplay sandbox policy (no FS/network/process).
 * @return Default MtVm2Sandbox configuration.
 */
MtVm2Sandbox mt_vm2_sandbox_default(void);

/**
 * @brief Returns a strict sandbox policy suitable for untrusted mod scripts.
 * @return Strict MtVm2Sandbox configuration.
 */
MtVm2Sandbox mt_vm2_sandbox_strict(void);

/**
 * @brief Validates a VM 2.0 program and computes its deterministic FNV-1a hash.
 * @param program Program structure to validate and finalize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_vm2_program_finalize(MtVm2Program *program);

/**
 * @brief Initializes a clean VM 2.0 runtime state bound to a finalized program.
 * @param vm Output runtime state to initialize.
 * @param program Finalized bytecode program.
 * @param sandbox Valid sandbox quotas and capability flags.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_vm2_init(MtVm2State *vm, const MtVm2Program *program,
                     MtVm2Sandbox sandbox);

/**
 * @brief Resumes execution from READY or YIELDED state (or immediately from
 * wait states).
 * @param vm Active VM 2.0 runtime state.
 * @param program Matching finalized bytecode program.
 * @param ctx Optional host binding table and user data.
 * @return MT_SUCCESS on clean suspend/finish, or error code on fault.
 */
MtResult mt_vm2_resume(MtVm2State *vm, const MtVm2Program *program,
                       const MtVm2Context *ctx);

/**
 * @brief Advances coroutine timers deterministically with carry-over across
 * consecutive waits.
 * @param vm Active VM 2.0 runtime state.
 * @param program Matching finalized bytecode program.
 * @param ctx Optional host binding table and user data.
 * @param tick Frames and nanoseconds to advance.
 * @return MT_SUCCESS on clean wait/suspend/finish, or error code on fault.
 */
MtResult mt_vm2_tick(MtVm2State *vm, const MtVm2Program *program,
                     const MtVm2Context *ctx, MtVm2TickInput tick);

/**
 * @brief Delivers a named event to a coroutine suspended in WAIT_EVENT.
 * @param vm Active VM 2.0 runtime state.
 * @param program Matching finalized bytecode program.
 * @param ctx Optional host binding table and user data.
 * @param event Event name and integer payload to deliver.
 * @param out_delivered Optional flag set to true if the coroutine resumed.
 * @return MT_SUCCESS if ignored or resumed cleanly, or error code on fault.
 */
MtResult mt_vm2_signal(MtVm2State *vm, const MtVm2Program *program,
                       const MtVm2Context *ctx, MtVm2Event event,
                       bool *out_delivered);

/**
 * @brief Computes a portable FNV-1a hash of the active VM 2.0 runtime state.
 * @param vm Valid VM 2.0 runtime state.
 * @return Non-zero FNV-1a hash, or 0 if vm is NULL or invalid.
 */
uint64_t mt_vm2_state_hash(const MtVm2State *vm);

/**
 * @brief Returns the exact serialized little-endian snapshot size in bytes.
 * @param vm Valid VM 2.0 runtime state.
 * @return Required byte count, or 0 if vm is NULL or invalid.
 */
size_t mt_vm2_snapshot_size(const MtVm2State *vm);

/**
 * @brief Serializes VM 2.0 state into a portable checksummed binary snapshot.
 * Leaves out_buf untouched when returning an error.
 * @param vm Valid VM 2.0 runtime state.
 * @param out_buf Destination buffer.
 * @param buf_cap Capacity of out_buf in bytes.
 * @param out_size Optional pointer receiving bytes written.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_vm2_snapshot_save(const MtVm2State *vm, uint8_t *out_buf,
                              size_t buf_cap, size_t *out_size);

/**
 * @brief Atomically verifies and restores a VM 2.0 snapshot bound to program.
 * Leaves vm untouched when verification fails.
 * @param vm Destination runtime state.
 * @param program Matching finalized bytecode program.
 * @param buf Serialized snapshot bytes.
 * @param buf_size Length of buf in bytes.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_vm2_snapshot_load(MtVm2State *vm, const MtVm2Program *program,
                              const uint8_t *buf, size_t buf_size);

/**
 * @brief Compiles typed Mathot Script 2.0 source into finalized VM 2.0
 * bytecode. Zeroes out on any error and records line/column in out_err.
 * @param source NUL-terminated Mathot Script 2.0 source text.
 * @param hosts Optional capability-gated host bindings array.
 * @param host_count Number of entries in hosts.
 * @param out Destination bytecode program buffer.
 * @param out_err Optional error diagnostic output.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_script2_compile(const char *source, const MtVm2HostBinding *hosts,
                            size_t host_count, MtVm2Program *out,
                            MtScript2Error *out_err);

/**
 * @brief Looks up a top-level variable index by name in a VM 2.0 program.
 * @param program Compiled VM 2.0 program.
 * @param name NUL-terminated variable identifier.
 * @return Non-negative symbol index, or -1 if not found.
 */
int mt_script2_find_var(const MtVm2Program *program, const char *name);

/**
 * @brief Looks up a compiled Script 2.0 function index by name.
 * @param program Compiled VM 2.0 program.
 * @param name NUL-terminated function identifier.
 * @return Index in 0..(int)program->func_count - 1, or -1 when program or name
 * is NULL, name is empty, or no matching function exists.
 */
int mt_script2_find_func(const MtVm2Program *program, const char *name);

/**
 * @brief Invokes one compiled Script 2.0 function by name with typed
 * arguments.
 *
 * Validates the program, context, sandbox, and call specification, checks the
 * argument count and optional argument types against the compiled signature,
 * installs a synthetic root call frame, and executes the function body in a
 * single slice. The resulting state is left in vm so callers can inspect
 * vm->status, vm->result, and vm->fault.
 *
 * @param vm Output runtime state receiving the executed coroutine.
 * @param program Finalized bytecode program containing the function.
 * @param ctx Optional host binding table and user data.
 * @param sandbox Sandbox quotas and capability flags.
 * @param call Function name, argument values, and optional argument types.
 * @return MT_SUCCESS on clean finish/suspend, or an error code on rejection or
 * fault.
 */
MtResult mt_vm2_call(MtVm2State *vm, const MtVm2Program *program,
                     const MtVm2Context *ctx, MtVm2Sandbox sandbox,
                     MtVm2CallSpec call);

/**
 * @brief Compiles, initializes, and runs a Mathot Script 2.0 program once.
 * @param source NUL-terminated Mathot Script 2.0 source text.
 * @param ctx Optional host binding context.
 * @param sandbox Sandbox quotas and capability flags.
 * @param out_state Receives the resulting VM 2.0 state.
 * @param out_err Optional compile diagnostic output.
 * @return MT_SUCCESS on clean finish/suspend, or error code on failure.
 */
MtResult mt_script2_eval(const char *source, const MtVm2Context *ctx,
                         MtVm2Sandbox sandbox, MtVm2State *out_state,
                         MtScript2Error *out_err);

/**
 * @brief Returns the 1-based source line associated with a bytecode PC.
 * @param program Compiled VM 2.0 program.
 * @param pc Instruction index to look up.
 * @return 1-based source line number, or 0 if unavailable.
 */
uint32_t mt_vm2_pc_line(const MtVm2Program *program, uint32_t pc);

/**
 * @brief Advances VM 2.0 execution under debugger breakpoints and step mode.
 * @param vm Active VM 2.0 runtime state.
 * @param program Matching finalized bytecode program with debug metadata.
 * @param ctx Optional host binding context.
 * @param spec Active breakpoints and requested step mode.
 * @param out_stop Output stop location and stop reason.
 * @return MT_SUCCESS on stop/suspend/finish, or error code on fault.
 */
MtResult mt_vm2_debug_step(MtVm2State *vm, const MtVm2Program *program,
                           const MtVm2Context *ctx, MtVm2DebugSpec spec,
                           MtVm2DebugStop *out_stop);

/**
 * @brief Captures the current VM 2.0 call stack from innermost frame outward.
 * @param vm Active or faulted VM 2.0 runtime state.
 * @param program Matching compiled bytecode program.
 * @param out_frames Destination buffer for stack frames.
 * @param max_frames Maximum frames to write into out_frames.
 * @return Number of frames written (0 on invalid input).
 */
size_t mt_vm2_debug_stack(const MtVm2State *vm, const MtVm2Program *program,
                          MtVm2StackFrame *out_frames, size_t max_frames);

/**
 * @brief Reads live local variables and parameters for the requested frame.
 * @param vm Active or faulted VM 2.0 runtime state.
 * @param program Matching compiled bytecode program.
 * @param frame_index 0 for active frame, increasing toward "<main>".
 * @param out_vars Destination buffer for live variable watch entries.
 * @param max_vars Maximum entries to write into out_vars.
 * @return Number of variable entries written (0 if invalid or empty).
 */
size_t mt_vm2_debug_locals(const MtVm2State *vm, const MtVm2Program *program,
                           uint8_t frame_index, MtVm2VarWatch *out_vars,
                           size_t max_vars);

#endif
