#include <limits.h>
#include <mathot/script_vm.h>
#include <string.h>

enum : uint64_t {
  VM2_FNV_OFFSET = 14695981039346656037ULL,
  VM2_FNV_PRIME = 1099511628211ULL
};

enum : size_t { VM2_SNAP_HEADER_BYTES = 28U };

/* Snapshot fixed body exact byte layout (little-endian):
 * - sandbox: max_steps_per_resume(u64), max_total_steps(u64),
 *   max_call_depth(u32), max_host_calls(u32), max_arrays(u32),
 *   max_array_cells(u32), allowed_caps(u32) -> 36 bytes
 * - scalars: status(u32), fault(u32), pc(u32), reg_base(u8), call_depth(u8),
 *   array_count(u8), wait_event_index(u8), wait_event_dst_reg(u8),
 *   reserved[1](u8), array_cells_used(u16) -> 20 bytes
 * - waits: wait_frames_remaining(u64), wait_ns_remaining(u64),
 *   wait_event_hash(u64) -> 24 bytes
 * - counters/results: result(i64), yield_value(i64), last_resume_steps(u64),
 *   total_steps(u64), total_host_calls(u64) -> 40 bytes
 * - regs: 64 * i64 -> 512 bytes
 * Total fixed body = 36 + 20 + 24 + 40 + 512 = 632 bytes.
 */
enum : size_t { VM2_SNAP_BODY_FIXED = 36U + 20U + 24U + 40U + 512U };

static uint64_t fnv_u8(uint64_t h, uint8_t byte) {
  h ^= (uint64_t)byte;
  h *= VM2_FNV_PRIME;
  return h;
}

static uint64_t fnv_u16_le(uint64_t h, uint16_t v) {
  h = fnv_u8(h, (uint8_t)((uint32_t)v & 0xFFU));
  h = fnv_u8(h, (uint8_t)(((uint32_t)v >> 8U) & 0xFFU));
  return h;
}

static uint64_t fnv_u32_le(uint64_t h, uint32_t v) {
  for (uint32_t i = 0U; i < 4U; ++i)
    h = fnv_u8(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
  return h;
}

static uint64_t fnv_u64_le(uint64_t h, uint64_t v) {
  for (uint32_t i = 0U; i < 8U; ++i)
    h = fnv_u8(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
  return h;
}

static uint64_t fnv_bytes(uint64_t h, const uint8_t *data, size_t len) {
  for (size_t i = 0U; i < len; ++i)
    h = fnv_u8(h, data[i]);
  return h;
}

static uint64_t fnv_cstr(uint64_t h, const char *s) {
  size_t i = 0U;
  while (s[i] != '\0') {
    h = fnv_u8(h, (uint8_t)s[i]);
    ++i;
  }
  return fnv_u8(h, 0U);
}

static uint64_t hash_cstr(const char *s) { return fnv_cstr(VM2_FNV_OFFSET, s); }

static uint64_t i64_to_u64_bits(int64_t v) { return (uint64_t)v; }

static int64_t u64_bits_to_i64(uint64_t u) {
  if (u <= (uint64_t)INT64_MAX)
    return (int64_t)u;
  return (int64_t)(u - (uint64_t)INT64_MIN) + INT64_MIN;
}

static void write_u16_le(uint8_t *dst, uint16_t v) {
  dst[0] = (uint8_t)((uint32_t)v & 0xFFU);
  dst[1] = (uint8_t)(((uint32_t)v >> 8U) & 0xFFU);
}

static void write_u32_le(uint8_t *dst, uint32_t v) {
  for (uint32_t i = 0U; i < 4U; ++i)
    dst[i] = (uint8_t)((v >> (i * 8U)) & 0xFFU);
}

static void write_u64_le(uint8_t *dst, uint64_t v) {
  for (uint32_t i = 0U; i < 8U; ++i)
    dst[i] = (uint8_t)((v >> (i * 8U)) & 0xFFU);
}

static uint16_t read_u16_le(const uint8_t *src) {
  return (uint16_t)((uint32_t)src[0] | ((uint32_t)src[1] << 8U));
}

static uint32_t read_u32_le(const uint8_t *src) {
  uint32_t v = 0U;
  for (uint32_t i = 0U; i < 4U; ++i)
    v |= (uint32_t)src[i] << (i * 8U);
  return v;
}

static uint64_t read_u64_le(const uint8_t *src) {
  uint64_t v = 0ULL;
  for (uint32_t i = 0U; i < 8U; ++i)
    v |= (uint64_t)src[i] << (i * 8U);
  return v;
}

static bool safe_add_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if ((rhs > 0 && lhs > INT64_MAX - rhs) || (rhs < 0 && lhs < INT64_MIN - rhs))
    return false;
  *out = lhs + rhs;
  return true;
}

static bool safe_sub_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if ((rhs < 0 && lhs > INT64_MAX + rhs) || (rhs > 0 && lhs < INT64_MIN + rhs))
    return false;
  *out = lhs - rhs;
  return true;
}

static bool safe_mul_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (lhs == 0 || rhs == 0) {
    *out = 0;
    return true;
  }
  if ((lhs == -1 && rhs == INT64_MIN) || (rhs == -1 && lhs == INT64_MIN))
    return false;
  if (lhs > 0) {
    if (rhs > 0) {
      if (lhs > INT64_MAX / rhs)
        return false;
    } else if (rhs < INT64_MIN / lhs) {
      return false;
    }
  } else {
    if (rhs > 0) {
      if (lhs < INT64_MIN / rhs)
        return false;
    } else if (lhs < INT64_MAX / rhs) {
      return false;
    }
  }
  *out = lhs * rhs;
  return true;
}

static bool safe_div_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (rhs == 0 || (lhs == INT64_MIN && rhs == -1))
    return false;
  *out = lhs / rhs;
  return true;
}

static bool safe_mod_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (rhs == 0 || (lhs == INT64_MIN && rhs == -1))
    return false;
  *out = lhs % rhs;
  return true;
}

static bool safe_neg_i64(int64_t val, int64_t *out) {
  if (val == INT64_MIN)
    return false;
  *out = -val;
  return true;
}

typedef struct {
  uint64_t hi;
  uint64_t lo;
} U128;

typedef struct {
  uint64_t left;
  uint64_t right;
} U64Pair;

static U128 mul_u64_u64(U64Pair ops) {
  const uint64_t a_lo = ops.left & 0xFFFFFFFFULL;
  const uint64_t a_hi = ops.left >> 32U;
  const uint64_t b_lo = ops.right & 0xFFFFFFFFULL;
  const uint64_t b_hi = ops.right >> 32U;

  const uint64_t p0 = a_lo * b_lo;
  const uint64_t p1 = a_lo * b_hi;
  const uint64_t p2 = a_hi * b_lo;
  const uint64_t p3 = a_hi * b_hi;

  const uint64_t mid1 = (p0 >> 32U) + (p1 & 0xFFFFFFFFULL);
  const uint64_t mid2 = mid1 + (p2 & 0xFFFFFFFFULL);

  const uint64_t lo = (p0 & 0xFFFFFFFFULL) | ((mid2 & 0xFFFFFFFFULL) << 32U);
  const uint64_t hi = p3 + (p1 >> 32U) + (p2 >> 32U) + (mid2 >> 32U);
  return (U128){.hi = hi, .lo = lo};
}

static uint64_t abs_i64_to_u64(int64_t v) {
  if (v >= 0)
    return (uint64_t)v;
  return (uint64_t)(-(v + 1)) + 1ULL;
}

static bool apply_sign_u64(uint64_t mag, bool neg, int64_t *out) {
  if (!neg) {
    if (mag > (uint64_t)INT64_MAX)
      return false;
    *out = (int64_t)mag;
    return true;
  }
  const uint64_t max_neg_mag = (uint64_t)INT64_MAX + 1ULL;
  if (mag > max_neg_mag)
    return false;
  if (mag == max_neg_mag) {
    *out = INT64_MIN;
    return true;
  }
  *out = -(int64_t)mag;
  return true;
}

static bool safe_fixed_mul_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  const uint64_t scale = (uint64_t)MT_VM2_FIXED_SCALE;
  const bool neg = (lhs < 0) != (rhs < 0);
  const U128 prod = mul_u64_u64(
      (U64Pair){.left = abs_i64_to_u64(lhs), .right = abs_i64_to_u64(rhs)});
  if (prod.hi >= scale)
    return false;
  const uint64_t n_hi = (prod.hi << 32U) | (prod.lo >> 32U);
  const uint64_t q_hi = n_hi / scale;
  const uint64_t rem1 = n_hi % scale;
  if (q_hi > 0xFFFFFFFFULL)
    return false;
  const uint64_t n_lo = (rem1 << 32U) | (prod.lo & 0xFFFFFFFFULL);
  const uint64_t q_lo = n_lo / scale;
  const uint64_t mag = (q_hi << 32U) | q_lo;
  return apply_sign_u64(mag, neg, out);
}

static bool safe_fixed_div_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (rhs == 0)
    return false;
  const uint64_t scale = (uint64_t)MT_VM2_FIXED_SCALE;
  const bool neg = (lhs < 0) != (rhs < 0);
  const uint64_t ub = abs_i64_to_u64(rhs);
  const U128 num =
      mul_u64_u64((U64Pair){.left = abs_i64_to_u64(lhs), .right = scale});
  if (num.hi >= ub)
    return false;
  uint64_t rem = num.hi;
  uint64_t lo = num.lo;
  uint64_t q = 0ULL;
  for (uint32_t bit = 0U; bit < 64U; ++bit) {
    const uint64_t carry = rem >> 63U;
    rem = (rem << 1U) | (lo >> 63U);
    lo <<= 1U;
    q <<= 1U;
    if (carry != 0ULL || rem >= ub) {
      rem -= ub;
      q |= 1ULL;
    }
  }
  return apply_sign_u64(q, neg, out);
}

static bool decode_valid_op(uint32_t raw_op, MtVm2Op *out_op) {
  if (raw_op > (uint32_t)MT_VM2_AWAIT_EVENT)
    return false;
  switch (raw_op) {
  case 0U:
    *out_op = MT_VM2_HALT;
    return true;
  case 1U:
    *out_op = MT_VM2_LOAD_K;
    return true;
  case 2U:
    *out_op = MT_VM2_LOAD_I16;
    return true;
  case 3U:
    *out_op = MT_VM2_MOV;
    return true;
  case 4U:
    *out_op = MT_VM2_ADD;
    return true;
  case 5U:
    *out_op = MT_VM2_SUB;
    return true;
  case 6U:
    *out_op = MT_VM2_MUL;
    return true;
  case 7U:
    *out_op = MT_VM2_DIV;
    return true;
  case 8U:
    *out_op = MT_VM2_MOD;
    return true;
  case 9U:
    *out_op = MT_VM2_NEG;
    return true;
  case 10U:
    *out_op = MT_VM2_FMUL;
    return true;
  case 11U:
    *out_op = MT_VM2_FDIV;
    return true;
  case 12U:
    *out_op = MT_VM2_ITOF;
    return true;
  case 13U:
    *out_op = MT_VM2_FTOI;
    return true;
  case 14U:
    *out_op = MT_VM2_EQ;
    return true;
  case 15U:
    *out_op = MT_VM2_NE;
    return true;
  case 16U:
    *out_op = MT_VM2_LT;
    return true;
  case 17U:
    *out_op = MT_VM2_LE;
    return true;
  case 18U:
    *out_op = MT_VM2_GT;
    return true;
  case 19U:
    *out_op = MT_VM2_GE;
    return true;
  case 20U:
    *out_op = MT_VM2_AND;
    return true;
  case 21U:
    *out_op = MT_VM2_OR;
    return true;
  case 22U:
    *out_op = MT_VM2_NOT;
    return true;
  case 23U:
    *out_op = MT_VM2_JMP;
    return true;
  case 24U:
    *out_op = MT_VM2_JZ;
    return true;
  case 25U:
    *out_op = MT_VM2_JNZ;
    return true;
  case 26U:
    *out_op = MT_VM2_CALL;
    return true;
  case 27U:
    *out_op = MT_VM2_RET;
    return true;
  case 28U:
    *out_op = MT_VM2_ARR_NEW;
    return true;
  case 29U:
    *out_op = MT_VM2_ARR_GET;
    return true;
  case 30U:
    *out_op = MT_VM2_ARR_SET;
    return true;
  case 31U:
    *out_op = MT_VM2_ARR_LEN;
    return true;
  case 32U:
    *out_op = MT_VM2_HOST_CALL;
    return true;
  case 33U:
    *out_op = MT_VM2_YIELD;
    return true;
  case 34U:
    *out_op = MT_VM2_WAIT_FRAMES;
    return true;
  case 35U:
    *out_op = MT_VM2_WAIT_US;
    return true;
  case 36U:
    *out_op = MT_VM2_AWAIT_EVENT;
    return true;
  default:
    return false;
  }
}

static bool decode_status(uint32_t raw, MtVm2Status *out) {
  switch (raw) {
  case 0U:
    *out = MT_VM2_STATUS_READY;
    return true;
  case 1U:
    *out = MT_VM2_STATUS_YIELDED;
    return true;
  case 2U:
    *out = MT_VM2_STATUS_WAIT_FRAMES;
    return true;
  case 3U:
    *out = MT_VM2_STATUS_WAIT_TIME;
    return true;
  case 4U:
    *out = MT_VM2_STATUS_WAIT_EVENT;
    return true;
  case 5U:
    *out = MT_VM2_STATUS_FINISHED;
    return true;
  case 6U:
    *out = MT_VM2_STATUS_FAULTED;
    return true;
  default:
    return false;
  }
}

static bool decode_fault(uint32_t raw, MtVm2Fault *out) {
  switch (raw) {
  case 0U:
    *out = MT_VM2_FAULT_NONE;
    return true;
  case 1U:
    *out = MT_VM2_FAULT_STEP_BUDGET;
    return true;
  case 2U:
    *out = MT_VM2_FAULT_CALL_DEPTH;
    return true;
  case 3U:
    *out = MT_VM2_FAULT_HOST_CALL_BUDGET;
    return true;
  case 4U:
    *out = MT_VM2_FAULT_CAPABILITY_DENIED;
    return true;
  case 5U:
    *out = MT_VM2_FAULT_ARRAY_QUOTA;
    return true;
  case 6U:
    *out = MT_VM2_FAULT_OUT_OF_BOUNDS;
    return true;
  case 7U:
    *out = MT_VM2_FAULT_ARITHMETIC;
    return true;
  case 8U:
    *out = MT_VM2_FAULT_INVALID_OPCODE;
    return true;
  case 9U:
    *out = MT_VM2_FAULT_INVALID_WAIT;
    return true;
  case 10U:
    *out = MT_VM2_FAULT_HOST_ERROR;
    return true;
  default:
    return false;
  }
}

uint32_t mt_vm2_encode_abc(MtVm2InstrAbc instr) {
  return (uint32_t)instr.op | ((uint32_t)instr.a << 8U) |
         ((uint32_t)instr.b << 16U) | ((uint32_t)instr.c << 24U);
}

uint32_t mt_vm2_encode_abx(MtVm2InstrAbx instr) {
  return (uint32_t)instr.op | ((uint32_t)instr.a << 8U) |
         ((uint32_t)instr.bx << 16U);
}

MtVm2InstrAbc mt_vm2_decode_abc(uint32_t word) {
  MtVm2Op op = MT_VM2_OP_INVALID;
  (void)decode_valid_op(word & 0xFFU, &op);
  return (MtVm2InstrAbc){
      .op = op,
      .a = (uint8_t)((word >> 8U) & 0xFFU),
      .b = (uint8_t)((word >> 16U) & 0xFFU),
      .c = (uint8_t)((word >> 24U) & 0xFFU),
  };
}

MtVm2InstrAbx mt_vm2_decode_abx(uint32_t word) {
  MtVm2Op op = MT_VM2_OP_INVALID;
  (void)decode_valid_op(word & 0xFFU, &op);
  return (MtVm2InstrAbx){
      .op = op,
      .a = (uint8_t)((word >> 8U) & 0xFFU),
      .bx = (uint16_t)((word >> 16U) & 0xFFFFU),
  };
}

MtVm2Sandbox mt_vm2_sandbox_default(void) {
  return (MtVm2Sandbox){
      .max_steps_per_resume = 4096U,
      .max_total_steps = 65536U,
      .max_call_depth = 16U,
      .max_host_calls = 256U,
      .max_arrays = MT_VM2_ARRAYS_MAX,
      .max_array_cells = MT_VM2_ARRAY_CELLS_MAX,
      .allowed_caps = MT_VM2_CAP_SAFE_GAMEPLAY,
  };
}

MtVm2Sandbox mt_vm2_sandbox_strict(void) {
  return (MtVm2Sandbox){
      .max_steps_per_resume = 1024U,
      .max_total_steps = 16384U,
      .max_call_depth = 8U,
      .max_host_calls = 32U,
      .max_arrays = 4U,
      .max_array_cells = 64U,
      .allowed_caps = MT_VM2_CAP_WORLD_READ,
  };
}

static bool vm2_sandbox_valid(MtVm2Sandbox sb) {
  if (sb.max_steps_per_resume == 0U)
    return false;
  if (sb.max_call_depth == 0U || sb.max_call_depth > MT_VM2_CALL_STACK_MAX)
    return false;
  if (sb.max_arrays > MT_VM2_ARRAYS_MAX)
    return false;
  if (sb.max_array_cells > MT_VM2_ARRAY_CELLS_MAX)
    return false;
  return true;
}

static bool vm2_ctx_valid(const MtVm2Context *ctx) {
  if (!ctx)
    return true;
  if (ctx->host_count > MT_VM2_HOSTS_MAX)
    return false;
  if (ctx->host_count > 0U && !ctx->hosts)
    return false;
  return true;
}

static bool vm2_string_valid(const char str[MT_VM2_STRING_LEN_MAX]) {
  for (size_t i = 0U; i < MT_VM2_STRING_LEN_MAX; ++i) {
    if (str[i] == '\0')
      return i > 0U;
  }
  return false;
}

static bool vm2_program_struct_valid(const MtVm2Program *program) {
  if (!program)
    return false;
  if (program->length == 0U || program->length > MT_VM2_CODE_MAX)
    return false;
  if (program->const_count > MT_VM2_CONSTS_MAX)
    return false;
  if (program->string_count > MT_VM2_STRINGS_MAX)
    return false;
  if (program->var_count > MT_VM2_REGS_MAX)
    return false;
  if (program->func_count > MT_VM2_FUNCS_MAX ||
      program->local_count > MT_VM2_LOCALS_MAX)
    return false;
  for (size_t i = 0U; i < program->string_count; ++i) {
    if (!vm2_string_valid(program->strings[i]))
      return false;
  }
  return true;
}

static bool vm2_state_valid(const MtVm2State *vm, const MtVm2Program *program) {
  if (!vm || vm->program_hash == 0ULL)
    return false;
  if (!vm2_sandbox_valid(vm->sandbox))
    return false;
  if ((int)vm->status < (int)MT_VM2_STATUS_READY ||
      (int)vm->status > (int)MT_VM2_STATUS_FAULTED)
    return false;
  if ((int)vm->fault < (int)MT_VM2_FAULT_NONE ||
      (int)vm->fault > (int)MT_VM2_FAULT_HOST_ERROR)
    return false;
  if (vm->reg_base >= MT_VM2_REGS_MAX)
    return false;
  if (vm->call_depth > MT_VM2_CALL_STACK_MAX ||
      vm->call_depth > vm->sandbox.max_call_depth)
    return false;
  if (vm->array_count > MT_VM2_ARRAYS_MAX ||
      vm->array_count > vm->sandbox.max_arrays)
    return false;
  if (vm->array_cells_used > MT_VM2_ARRAY_CELLS_MAX ||
      vm->array_cells_used > vm->sandbox.max_array_cells)
    return false;
  if (vm->wait_event_dst_reg >= MT_VM2_REGS_MAX)
    return false;
  for (size_t i = 0U; i < vm->array_count; ++i) {
    const MtVm2ArrayDesc desc = vm->arrays[i];
    if (desc.length == 0U || desc.length > MT_VM2_ARRAY_LEN_MAX)
      return false;
    if ((size_t)desc.offset + (size_t)desc.length >
        (size_t)vm->array_cells_used)
      return false;
  }
  for (size_t i = 0U; i < vm->call_depth; ++i) {
    const MtVm2CallFrame fr = vm->call_frames[i];
    if (fr.prev_base >= MT_VM2_REGS_MAX || fr.ret_reg >= MT_VM2_REGS_MAX)
      return false;
    if (program && (size_t)fr.return_pc > program->length)
      return false;
  }
  if (program) {
    if (program->program_hash != vm->program_hash)
      return false;
    if ((size_t)vm->pc > program->length)
      return false;
    if (vm->status == MT_VM2_STATUS_WAIT_EVENT &&
        (size_t)vm->wait_event_index >= program->string_count)
      return false;
  } else if (vm->pc > MT_VM2_CODE_MAX) {
    return false;
  }
  return true;
}

MtResult mt_vm2_program_finalize(MtVm2Program *program) {
  if (!vm2_program_struct_valid(program))
    return MT_ERROR_INVALID_ARGUMENT;
  uint64_t h = VM2_FNV_OFFSET;
  h = fnv_u64_le(h, (uint64_t)program->length);
  for (size_t i = 0U; i < program->length; ++i)
    h = fnv_u32_le(h, program->code[i]);
  h = fnv_u64_le(h, (uint64_t)program->const_count);
  for (size_t i = 0U; i < program->const_count; ++i)
    h = fnv_u64_le(h, i64_to_u64_bits(program->consts[i]));
  h = fnv_u64_le(h, (uint64_t)program->string_count);
  for (size_t i = 0U; i < program->string_count; ++i)
    h = fnv_cstr(h, program->strings[i]);
  program->program_hash = (h == 0ULL) ? 1ULL : h;
  return MT_SUCCESS;
}

MtResult mt_vm2_init(MtVm2State *vm, const MtVm2Program *program,
                     MtVm2Sandbox sandbox) {
  if (!vm || !vm2_program_struct_valid(program) ||
      program->program_hash == 0ULL || !vm2_sandbox_valid(sandbox))
    return MT_ERROR_INVALID_ARGUMENT;
  *vm = (MtVm2State){
      .program_hash = program->program_hash,
      .sandbox = sandbox,
      .status = MT_VM2_STATUS_READY,
      .fault = MT_VM2_FAULT_NONE,
  };
  return MT_SUCCESS;
}

static MtResult vm2_fault(MtVm2State *vm, MtVm2Fault reason, MtResult err) {
  vm->status = MT_VM2_STATUS_FAULTED;
  vm->fault = reason;
  return err;
}

static bool vm2_reg_index(const MtVm2State *vm, uint8_t reg, size_t *out_abs) {
  const size_t idx = (size_t)vm->reg_base + (size_t)reg;
  if (idx >= MT_VM2_REGS_MAX)
    return false;
  *out_abs = idx;
  return true;
}

typedef struct {
  const MtVm2Program *program;
  const MtVm2Context *ctx;
  size_t *steps_in_slice;
} ExecEnv;

static MtResult vm2_exec_one(MtVm2State *vm, ExecEnv env) {
  const MtVm2Program *program = env.program;
  const MtVm2Context *ctx = env.ctx;
  size_t *steps = env.steps_in_slice;

  if (*steps >= vm->sandbox.max_steps_per_resume)
    return vm2_fault(vm, MT_VM2_FAULT_STEP_BUDGET, MT_ERROR_INVALID_ARGUMENT);
  if (vm->sandbox.max_total_steps > 0U &&
      vm->total_steps >= vm->sandbox.max_total_steps)
    return vm2_fault(vm, MT_VM2_FAULT_STEP_BUDGET, MT_ERROR_INVALID_ARGUMENT);

  const uint32_t word = program->code[vm->pc++];
  ++(*steps);
  ++vm->total_steps;
  ++vm->last_resume_steps;

  MtVm2Op op = MT_VM2_OP_INVALID;
  if (!decode_valid_op(word & 0xFFU, &op))
    return vm2_fault(vm, MT_VM2_FAULT_INVALID_OPCODE,
                     MT_ERROR_INVALID_ARGUMENT);

  const uint8_t a = (uint8_t)((word >> 8U) & 0xFFU);
  const uint8_t b = (uint8_t)((word >> 16U) & 0xFFU);
  const uint8_t c = (uint8_t)((word >> 24U) & 0xFFU);
  const uint16_t bx = (uint16_t)((word >> 16U) & 0xFFFFU);

  size_t ra = 0U;
  size_t rb = 0U;
  size_t rc = 0U;

  switch (op) {
  case MT_VM2_HALT:
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->result = vm->regs[ra];
    vm->status = MT_VM2_STATUS_FINISHED;
    return MT_SUCCESS;

  case MT_VM2_LOAD_K:
    if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->const_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = program->consts[bx];
    return MT_SUCCESS;

  case MT_VM2_LOAD_I16: {
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t imm = (bx <= 32767U) ? (int64_t)bx : (int64_t)bx - 65536LL;
    vm->regs[ra] = imm;
    return MT_SUCCESS;
  }

  case MT_VM2_MOV:
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = vm->regs[rb];
    return MT_SUCCESS;

  case MT_VM2_ADD:
  case MT_VM2_SUB:
  case MT_VM2_MUL:
  case MT_VM2_DIV:
  case MT_VM2_MOD:
  case MT_VM2_FMUL:
  case MT_VM2_FDIV: {
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
        !vm2_reg_index(vm, c, &rc))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    int64_t val = 0;
    bool ok = false;
    if (op == MT_VM2_ADD)
      ok = safe_add_i64(vm->regs[rb], vm->regs[rc], &val);
    else if (op == MT_VM2_SUB)
      ok = safe_sub_i64(vm->regs[rb], vm->regs[rc], &val);
    else if (op == MT_VM2_MUL)
      ok = safe_mul_i64(vm->regs[rb], vm->regs[rc], &val);
    else if (op == MT_VM2_DIV)
      ok = safe_div_i64(vm->regs[rb], vm->regs[rc], &val);
    else if (op == MT_VM2_MOD)
      ok = safe_mod_i64(vm->regs[rb], vm->regs[rc], &val);
    else if (op == MT_VM2_FMUL)
      ok = safe_fixed_mul_i64(vm->regs[rb], vm->regs[rc], &val);
    else
      ok = safe_fixed_div_i64(vm->regs[rb], vm->regs[rc], &val);
    if (!ok)
      return vm2_fault(vm, MT_VM2_FAULT_ARITHMETIC, MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = val;
    return MT_SUCCESS;
  }

  case MT_VM2_NEG:
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (!safe_neg_i64(vm->regs[rb], &vm->regs[ra]))
      return vm2_fault(vm, MT_VM2_FAULT_ARITHMETIC, MT_ERROR_INVALID_ARGUMENT);
    return MT_SUCCESS;

  case MT_VM2_ITOF:
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (!safe_mul_i64(vm->regs[rb], (int64_t)MT_VM2_FIXED_SCALE, &vm->regs[ra]))
      return vm2_fault(vm, MT_VM2_FAULT_ARITHMETIC, MT_ERROR_INVALID_ARGUMENT);
    return MT_SUCCESS;

  case MT_VM2_FTOI:
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = vm->regs[rb] / (int64_t)MT_VM2_FIXED_SCALE;
    return MT_SUCCESS;

  case MT_VM2_EQ:
  case MT_VM2_NE:
  case MT_VM2_LT:
  case MT_VM2_LE:
  case MT_VM2_GT:
  case MT_VM2_GE:
  case MT_VM2_AND:
  case MT_VM2_OR: {
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
        !vm2_reg_index(vm, c, &rc))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t lv = vm->regs[rb];
    const int64_t rv = vm->regs[rc];
    int64_t res = 0;
    if (op == MT_VM2_EQ)
      res = (lv == rv) ? 1 : 0;
    else if (op == MT_VM2_NE)
      res = (lv != rv) ? 1 : 0;
    else if (op == MT_VM2_LT)
      res = (lv < rv) ? 1 : 0;
    else if (op == MT_VM2_LE)
      res = (lv <= rv) ? 1 : 0;
    else if (op == MT_VM2_GT)
      res = (lv > rv) ? 1 : 0;
    else if (op == MT_VM2_GE)
      res = (lv >= rv) ? 1 : 0;
    else if (op == MT_VM2_AND)
      res = (lv != 0 && rv != 0) ? 1 : 0;
    else
      res = (lv != 0 || rv != 0) ? 1 : 0;
    vm->regs[ra] = res;
    return MT_SUCCESS;
  }

  case MT_VM2_NOT:
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = (vm->regs[rb] == 0) ? 1 : 0;
    return MT_SUCCESS;

  case MT_VM2_JMP:
    if ((size_t)bx >= program->length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->pc = (uint32_t)bx;
    return MT_SUCCESS;

  case MT_VM2_JZ:
    if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (vm->regs[ra] == 0)
      vm->pc = (uint32_t)bx;
    return MT_SUCCESS;

  case MT_VM2_JNZ:
    if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (vm->regs[ra] != 0)
      vm->pc = (uint32_t)bx;
    return MT_SUCCESS;

  case MT_VM2_CALL: {
    if ((size_t)bx >= program->length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (vm->call_depth >= vm->sandbox.max_call_depth ||
        vm->call_depth >= MT_VM2_CALL_STACK_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_CALL_DEPTH, MT_ERROR_INVALID_ARGUMENT);
    const size_t new_base = (size_t)vm->reg_base + (size_t)a;
    if (new_base >= MT_VM2_REGS_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_CALL_DEPTH, MT_ERROR_INVALID_ARGUMENT);
    vm->call_frames[vm->call_depth++] = (MtVm2CallFrame){
        .return_pc = (uint16_t)vm->pc,
        .prev_base = vm->reg_base,
        .ret_reg = (uint8_t)new_base,
    };
    vm->reg_base = (uint8_t)new_base;
    vm->pc = (uint32_t)bx;
    return MT_SUCCESS;
  }

  case MT_VM2_RET: {
    if (vm->call_depth == 0U || !vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t ret_val = vm->regs[ra];
    const MtVm2CallFrame fr = vm->call_frames[--vm->call_depth];
    if (vm->call_depth == 0U && (size_t)fr.return_pc == program->length) {
      vm->reg_base = 0U;
      vm->pc = (uint32_t)fr.return_pc;
      vm->result = ret_val;
      vm->status = MT_VM2_STATUS_FINISHED;
      return MT_SUCCESS;
    }
    vm->reg_base = fr.prev_base;
    vm->pc = (uint32_t)fr.return_pc;
    vm->regs[fr.ret_reg] = ret_val;
    return MT_SUCCESS;
  }

  case MT_VM2_ARR_NEW: {
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (bx == 0U || bx > MT_VM2_ARRAY_LEN_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (vm->array_count >= vm->sandbox.max_arrays ||
        vm->array_count >= MT_VM2_ARRAYS_MAX ||
        (size_t)vm->array_cells_used + (size_t)bx >
            (size_t)vm->sandbox.max_array_cells ||
        (size_t)vm->array_cells_used + (size_t)bx > MT_VM2_ARRAY_CELLS_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_ARRAY_QUOTA, MT_ERROR_OUT_OF_MEMORY);
    const uint16_t offset = vm->array_cells_used;
    for (uint16_t i = 0U; i < bx; ++i)
      vm->array_cells[offset + i] = 0;
    const uint8_t handle = vm->array_count++;
    vm->arrays[handle] = (MtVm2ArrayDesc){.offset = offset, .length = bx};
    vm->array_cells_used = (uint16_t)(offset + bx);
    vm->regs[ra] = (int64_t)handle;
    return MT_SUCCESS;
  }

  case MT_VM2_ARR_GET: {
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
        !vm2_reg_index(vm, c, &rc))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t h = vm->regs[rb];
    const int64_t idx = vm->regs[rc];
    if (h < 0 || (uint64_t)h >= vm->array_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const MtVm2ArrayDesc desc = vm->arrays[h];
    if (idx < 0 || (uint64_t)idx >= desc.length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = vm->array_cells[(size_t)desc.offset + (size_t)idx];
    return MT_SUCCESS;
  }

  case MT_VM2_ARR_SET: {
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
        !vm2_reg_index(vm, c, &rc))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t h = vm->regs[ra];
    const int64_t idx = vm->regs[rb];
    if (h < 0 || (uint64_t)h >= vm->array_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const MtVm2ArrayDesc desc = vm->arrays[h];
    if (idx < 0 || (uint64_t)idx >= desc.length)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->array_cells[(size_t)desc.offset + (size_t)idx] = vm->regs[rc];
    return MT_SUCCESS;
  }

  case MT_VM2_ARR_LEN: {
    if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t h = vm->regs[rb];
    if (h < 0 || (uint64_t)h >= vm->array_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->regs[ra] = (int64_t)vm->arrays[h].length;
    return MT_SUCCESS;
  }

  case MT_VM2_HOST_CALL: {
    if (!ctx || !ctx->hosts || (size_t)b >= ctx->host_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const MtVm2HostBinding host = ctx->hosts[b];
    if (!host.fn || (size_t)c != host.arity ||
        host.arity > MT_VM2_HOST_ARITY_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if (!vm2_reg_index(vm, a, &ra) || ra + (size_t)c > MT_VM2_REGS_MAX)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    if ((host.required_caps & ~vm->sandbox.allowed_caps) != 0U)
      return vm2_fault(vm, MT_VM2_FAULT_CAPABILITY_DENIED,
                       MT_ERROR_UNSUPPORTED);
    if (vm->sandbox.max_host_calls > 0U &&
        vm->total_host_calls >= (uint64_t)vm->sandbox.max_host_calls)
      return vm2_fault(vm, MT_VM2_FAULT_HOST_CALL_BUDGET,
                       MT_ERROR_INVALID_ARGUMENT);
    int64_t args[MT_VM2_HOST_ARITY_MAX] = {0};
    for (size_t i = 0U; i < host.arity; ++i)
      args[i] = vm->regs[ra + i];
    int64_t ret = 0;
    ++vm->total_host_calls;
    const MtResult hr = host.fn(ctx->user_data, args, host.arity, &ret);
    if (hr != MT_SUCCESS)
      return vm2_fault(vm, MT_VM2_FAULT_HOST_ERROR, hr);
    vm->regs[ra] = ret;
    return MT_SUCCESS;
  }

  case MT_VM2_YIELD:
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->yield_value = vm->regs[ra];
    vm->status = MT_VM2_STATUS_YIELDED;
    return MT_SUCCESS;

  case MT_VM2_WAIT_FRAMES: {
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t n = vm->regs[ra];
    if (n < 0)
      return vm2_fault(vm, MT_VM2_FAULT_INVALID_WAIT,
                       MT_ERROR_INVALID_ARGUMENT);
    if (n > 0) {
      vm->wait_frames_remaining = (uint64_t)n;
      vm->status = MT_VM2_STATUS_WAIT_FRAMES;
    }
    return MT_SUCCESS;
  }

  case MT_VM2_WAIT_US: {
    if (!vm2_reg_index(vm, a, &ra))
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    const int64_t us = vm->regs[ra];
    if (us < 0 || (uint64_t)us > UINT64_MAX / 1000ULL)
      return vm2_fault(vm, MT_VM2_FAULT_INVALID_WAIT,
                       MT_ERROR_INVALID_ARGUMENT);
    if (us > 0) {
      vm->wait_ns_remaining = (uint64_t)us * 1000ULL;
      vm->status = MT_VM2_STATUS_WAIT_TIME;
    }
    return MT_SUCCESS;
  }

  case MT_VM2_AWAIT_EVENT:
    if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->string_count)
      return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS,
                       MT_ERROR_INVALID_ARGUMENT);
    vm->wait_event_index = (uint8_t)bx;
    vm->wait_event_dst_reg = (uint8_t)ra;
    vm->wait_event_hash = hash_cstr(program->strings[bx]);
    vm->status = MT_VM2_STATUS_WAIT_EVENT;
    return MT_SUCCESS;

  case MT_VM2_OP_INVALID:
    return vm2_fault(vm, MT_VM2_FAULT_INVALID_OPCODE,
                     MT_ERROR_INVALID_ARGUMENT);
  }
  return vm2_fault(vm, MT_VM2_FAULT_INVALID_OPCODE, MT_ERROR_INVALID_ARGUMENT);
}

static MtResult vm2_exec_slice(MtVm2State *vm, ExecEnv env) {
  const MtVm2Program *program = env.program;
  vm->status = MT_VM2_STATUS_READY;
  vm->fault = MT_VM2_FAULT_NONE;

  while ((size_t)vm->pc < program->length) {
    const MtResult er = vm2_exec_one(vm, env);
    if (er != MT_SUCCESS)
      return er;
    if (vm->status != MT_VM2_STATUS_READY)
      return MT_SUCCESS;
  }

  vm->result = 0;
  vm->status = MT_VM2_STATUS_FINISHED;
  return MT_SUCCESS;
}

int mt_script2_find_func(const MtVm2Program *program, const char *name) {
  if (!program || !name || name[0] == '\0')
    return -1;
  for (size_t i = 0U; i < program->func_count && i < MT_VM2_FUNCS_MAX; ++i) {
    if (strcmp(program->funcs[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

MtResult mt_vm2_call(MtVm2State *vm, const MtVm2Program *program,
                     const MtVm2Context *ctx, MtVm2Sandbox sandbox,
                     MtVm2CallSpec call) {
  if (!vm || !vm2_program_struct_valid(program) ||
      program->program_hash == 0ULL || !vm2_ctx_valid(ctx) ||
      !vm2_sandbox_valid(sandbox) || !call.name || call.name[0] == '\0' ||
      call.arg_count > 8U || (call.arg_count > 0U && !call.args))
    return MT_ERROR_INVALID_ARGUMENT;
  const int fn_idx = mt_script2_find_func(program, call.name);
  if (fn_idx < 0)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVm2FuncInfo *fi = &program->funcs[fn_idx];
  if (call.arg_count != (size_t)fi->param_count)
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < call.arg_count; ++i) {
    if (call.arg_types && call.arg_types[i] != fi->param_types[i])
      return MT_ERROR_INVALID_ARGUMENT;
    if (fi->param_types[i] == MT_VM2_TYPE_BOOL && call.args[i] != 0 &&
        call.args[i] != 1)
      return MT_ERROR_INVALID_ARGUMENT;
  }
  if (sandbox.max_call_depth < 1U || (size_t)fi->entry_pc >= program->length)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult ir = mt_vm2_init(vm, program, sandbox);
  if (ir != MT_SUCCESS)
    return ir;
  for (size_t i = 0U; i < call.arg_count; ++i)
    vm->regs[i] = call.args[i];
  vm->call_frames[0] = (MtVm2CallFrame){
      .return_pc = (uint16_t)program->length, .prev_base = 0U, .ret_reg = 0U};
  vm->call_depth = 1U;
  vm->reg_base = 0U;
  vm->pc = (uint32_t)fi->entry_pc;
  size_t steps = 0U;
  return vm2_exec_slice(
      vm, (ExecEnv){.program = program, .ctx = ctx, .steps_in_slice = &steps});
}

MtResult mt_vm2_resume(MtVm2State *vm, const MtVm2Program *program,
                       const MtVm2Context *ctx) {
  if (!vm || !vm2_program_struct_valid(program) || !vm2_ctx_valid(ctx) ||
      !vm2_state_valid(vm, program))
    return MT_ERROR_INVALID_ARGUMENT;
  if (vm->status == MT_VM2_STATUS_FINISHED)
    return MT_SUCCESS;
  if (vm->status == MT_VM2_STATUS_FAULTED)
    return MT_ERROR_INVALID_ARGUMENT;
  vm->last_resume_steps = 0U;
  vm->wait_frames_remaining = 0ULL;
  vm->wait_ns_remaining = 0ULL;
  vm->wait_event_hash = 0ULL;
  vm->wait_event_index = 0U;
  vm->wait_event_dst_reg = 0U;
  size_t steps = 0U;
  return vm2_exec_slice(
      vm, (ExecEnv){.program = program, .ctx = ctx, .steps_in_slice = &steps});
}

MtResult mt_vm2_tick(MtVm2State *vm, const MtVm2Program *program,
                     const MtVm2Context *ctx, MtVm2TickInput tick) {
  if (!vm || !vm2_program_struct_valid(program) || !vm2_ctx_valid(ctx) ||
      !vm2_state_valid(vm, program))
    return MT_ERROR_INVALID_ARGUMENT;
  if (vm->status == MT_VM2_STATUS_FINISHED)
    return MT_SUCCESS;
  if (vm->status == MT_VM2_STATUS_FAULTED)
    return MT_ERROR_INVALID_ARGUMENT;

  vm->last_resume_steps = 0U;
  size_t steps = 0U;
  const ExecEnv env = {
      .program = program, .ctx = ctx, .steps_in_slice = &steps};

  if (vm->status == MT_VM2_STATUS_READY ||
      vm->status == MT_VM2_STATUS_YIELDED) {
    return vm2_exec_slice(vm, env);
  }
  if (vm->status == MT_VM2_STATUS_WAIT_EVENT) {
    return MT_SUCCESS;
  }
  if (vm->status == MT_VM2_STATUS_WAIT_FRAMES) {
    uint64_t rem = tick.frames;
    while (vm->status == MT_VM2_STATUS_WAIT_FRAMES && rem > 0ULL) {
      if (rem < vm->wait_frames_remaining) {
        vm->wait_frames_remaining -= rem;
        return MT_SUCCESS;
      }
      rem -= vm->wait_frames_remaining;
      vm->wait_frames_remaining = 0ULL;
      const MtResult r = vm2_exec_slice(vm, env);
      if (r != MT_SUCCESS)
        return r;
    }
    return MT_SUCCESS;
  }
  if (vm->status == MT_VM2_STATUS_WAIT_TIME) {
    uint64_t rem = tick.delta_ns;
    while (vm->status == MT_VM2_STATUS_WAIT_TIME && rem > 0ULL) {
      if (rem < vm->wait_ns_remaining) {
        vm->wait_ns_remaining -= rem;
        return MT_SUCCESS;
      }
      rem -= vm->wait_ns_remaining;
      vm->wait_ns_remaining = 0ULL;
      const MtResult r = vm2_exec_slice(vm, env);
      if (r != MT_SUCCESS)
        return r;
    }
    return MT_SUCCESS;
  }
  return MT_ERROR_INVALID_ARGUMENT;
}

MtResult mt_vm2_signal(MtVm2State *vm, const MtVm2Program *program,
                       const MtVm2Context *ctx, MtVm2Event event,
                       bool *out_delivered) {
  if (out_delivered)
    *out_delivered = false;
  if (!vm || !vm2_program_struct_valid(program) || !vm2_ctx_valid(ctx) ||
      !event.name || event.name[0] == '\0' || !vm2_state_valid(vm, program))
    return MT_ERROR_INVALID_ARGUMENT;
  if (vm->status == MT_VM2_STATUS_FAULTED)
    return MT_ERROR_INVALID_ARGUMENT;
  if (vm->status != MT_VM2_STATUS_WAIT_EVENT)
    return MT_SUCCESS;

  const uint64_t ev_hash = hash_cstr(event.name);
  if (ev_hash != vm->wait_event_hash ||
      strcmp(program->strings[vm->wait_event_index], event.name) != 0)
    return MT_SUCCESS;

  vm->regs[vm->wait_event_dst_reg] = event.payload;
  vm->wait_event_hash = 0ULL;
  vm->wait_event_index = 0U;
  vm->wait_event_dst_reg = 0U;
  vm->last_resume_steps = 0U;
  if (out_delivered)
    *out_delivered = true;
  size_t steps = 0U;
  return vm2_exec_slice(
      vm, (ExecEnv){.program = program, .ctx = ctx, .steps_in_slice = &steps});
}

uint64_t mt_vm2_state_hash(const MtVm2State *vm) {
  if (!vm2_state_valid(vm, NULL))
    return 0ULL;
  uint64_t h = VM2_FNV_OFFSET;
  h = fnv_u64_le(h, vm->program_hash);
  h = fnv_u64_le(h, (uint64_t)vm->sandbox.max_steps_per_resume);
  h = fnv_u64_le(h, (uint64_t)vm->sandbox.max_total_steps);
  h = fnv_u32_le(h, vm->sandbox.max_call_depth);
  h = fnv_u32_le(h, vm->sandbox.max_host_calls);
  h = fnv_u32_le(h, vm->sandbox.max_arrays);
  h = fnv_u32_le(h, vm->sandbox.max_array_cells);
  h = fnv_u32_le(h, vm->sandbox.allowed_caps);
  h = fnv_u32_le(h, (uint32_t)vm->status);
  h = fnv_u32_le(h, (uint32_t)vm->fault);
  h = fnv_u32_le(h, vm->pc);
  h = fnv_u8(h, vm->reg_base);
  h = fnv_u8(h, vm->call_depth);
  h = fnv_u8(h, vm->array_count);
  h = fnv_u8(h, vm->wait_event_index);
  h = fnv_u8(h, vm->wait_event_dst_reg);
  h = fnv_u16_le(h, vm->array_cells_used);
  h = fnv_u64_le(h, vm->wait_frames_remaining);
  h = fnv_u64_le(h, vm->wait_ns_remaining);
  h = fnv_u64_le(h, vm->wait_event_hash);
  h = fnv_u64_le(h, i64_to_u64_bits(vm->result));
  h = fnv_u64_le(h, i64_to_u64_bits(vm->yield_value));
  h = fnv_u64_le(h, (uint64_t)vm->last_resume_steps);
  h = fnv_u64_le(h, (uint64_t)vm->total_steps);
  h = fnv_u64_le(h, vm->total_host_calls);
  for (size_t i = 0U; i < MT_VM2_REGS_MAX; ++i)
    h = fnv_u64_le(h, i64_to_u64_bits(vm->regs[i]));
  for (size_t i = 0U; i < vm->call_depth; ++i) {
    h = fnv_u16_le(h, vm->call_frames[i].return_pc);
    h = fnv_u8(h, vm->call_frames[i].prev_base);
    h = fnv_u8(h, vm->call_frames[i].ret_reg);
  }
  for (size_t i = 0U; i < vm->array_count; ++i) {
    h = fnv_u16_le(h, vm->arrays[i].offset);
    h = fnv_u16_le(h, vm->arrays[i].length);
  }
  for (size_t i = 0U; i < vm->array_cells_used; ++i)
    h = fnv_u64_le(h, i64_to_u64_bits(vm->array_cells[i]));
  return (h == 0ULL) ? 1ULL : h;
}

static size_t vm2_payload_size(const MtVm2State *vm) {
  return VM2_SNAP_BODY_FIXED + ((size_t)vm->call_depth * 4U) +
         ((size_t)vm->array_count * 4U) + ((size_t)vm->array_cells_used * 8U);
}

size_t mt_vm2_snapshot_size(const MtVm2State *vm) {
  if (!vm2_state_valid(vm, NULL))
    return 0U;
  return VM2_SNAP_HEADER_BYTES + vm2_payload_size(vm);
}

MtResult mt_vm2_snapshot_save(const MtVm2State *vm, uint8_t *out_buf,
                              size_t buf_cap, size_t *out_size) {
  if (!vm2_state_valid(vm, NULL) || !out_buf)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t payload_len = vm2_payload_size(vm);
  const size_t total = VM2_SNAP_HEADER_BYTES + payload_len;
  if (total > MT_VM2_SNAPSHOT_MAX_BYTES || buf_cap < total)
    return MT_ERROR_INVALID_ARGUMENT;

  write_u32_le(out_buf + 0U, MT_VM2_SNAPSHOT_MAGIC);
  write_u32_le(out_buf + 4U, MT_VM2_SNAPSHOT_VERSION);
  write_u64_le(out_buf + 8U, vm->program_hash);
  write_u32_le(out_buf + 16U, (uint32_t)payload_len);

  size_t off = VM2_SNAP_HEADER_BYTES;
  write_u64_le(out_buf + off, (uint64_t)vm->sandbox.max_steps_per_resume);
  off += 8U;
  write_u64_le(out_buf + off, (uint64_t)vm->sandbox.max_total_steps);
  off += 8U;
  write_u32_le(out_buf + off, vm->sandbox.max_call_depth);
  off += 4U;
  write_u32_le(out_buf + off, vm->sandbox.max_host_calls);
  off += 4U;
  write_u32_le(out_buf + off, vm->sandbox.max_arrays);
  off += 4U;
  write_u32_le(out_buf + off, vm->sandbox.max_array_cells);
  off += 4U;
  write_u32_le(out_buf + off, vm->sandbox.allowed_caps);
  off += 4U;

  write_u32_le(out_buf + off, (uint32_t)vm->status);
  off += 4U;
  write_u32_le(out_buf + off, (uint32_t)vm->fault);
  off += 4U;
  write_u32_le(out_buf + off, vm->pc);
  off += 4U;
  out_buf[off++] = vm->reg_base;
  out_buf[off++] = vm->call_depth;
  out_buf[off++] = vm->array_count;
  out_buf[off++] = vm->wait_event_index;
  out_buf[off++] = vm->wait_event_dst_reg;
  out_buf[off++] = 0U;
  write_u16_le(out_buf + off, vm->array_cells_used);
  off += 2U;

  write_u64_le(out_buf + off, vm->wait_frames_remaining);
  off += 8U;
  write_u64_le(out_buf + off, vm->wait_ns_remaining);
  off += 8U;
  write_u64_le(out_buf + off, vm->wait_event_hash);
  off += 8U;

  write_u64_le(out_buf + off, i64_to_u64_bits(vm->result));
  off += 8U;
  write_u64_le(out_buf + off, i64_to_u64_bits(vm->yield_value));
  off += 8U;
  write_u64_le(out_buf + off, (uint64_t)vm->last_resume_steps);
  off += 8U;
  write_u64_le(out_buf + off, (uint64_t)vm->total_steps);
  off += 8U;
  write_u64_le(out_buf + off, vm->total_host_calls);
  off += 8U;

  for (size_t i = 0U; i < MT_VM2_REGS_MAX; ++i) {
    write_u64_le(out_buf + off, i64_to_u64_bits(vm->regs[i]));
    off += 8U;
  }
  for (size_t i = 0U; i < vm->call_depth; ++i) {
    write_u16_le(out_buf + off, vm->call_frames[i].return_pc);
    off += 2U;
    out_buf[off++] = vm->call_frames[i].prev_base;
    out_buf[off++] = vm->call_frames[i].ret_reg;
  }
  for (size_t i = 0U; i < vm->array_count; ++i) {
    write_u16_le(out_buf + off, vm->arrays[i].offset);
    off += 2U;
    write_u16_le(out_buf + off, vm->arrays[i].length);
    off += 2U;
  }
  for (size_t i = 0U; i < vm->array_cells_used; ++i) {
    write_u64_le(out_buf + off, i64_to_u64_bits(vm->array_cells[i]));
    off += 8U;
  }

  uint64_t sum = VM2_FNV_OFFSET;
  sum = fnv_bytes(sum, out_buf, 20U);
  sum = fnv_bytes(sum, out_buf + VM2_SNAP_HEADER_BYTES, payload_len);
  write_u64_le(out_buf + 20U, sum);

  if (out_size)
    *out_size = off;
  return MT_SUCCESS;
}

MtResult mt_vm2_snapshot_load(MtVm2State *vm, const MtVm2Program *program,
                              const uint8_t *buf, size_t buf_size) {
  if (!vm || !vm2_program_struct_valid(program) ||
      program->program_hash == 0ULL || !buf ||
      buf_size < VM2_SNAP_HEADER_BYTES + VM2_SNAP_BODY_FIXED ||
      buf_size > MT_VM2_SNAPSHOT_MAX_BYTES)
    return MT_ERROR_INVALID_ARGUMENT;

  const uint32_t magic = read_u32_le(buf + 0U);
  const uint32_t version = read_u32_le(buf + 4U);
  const uint64_t prog_hash = read_u64_le(buf + 8U);
  const uint32_t payload_len = read_u32_le(buf + 16U);
  const uint64_t stored_sum = read_u64_le(buf + 20U);

  if (magic != MT_VM2_SNAPSHOT_MAGIC || version != MT_VM2_SNAPSHOT_VERSION ||
      prog_hash != program->program_hash)
    return MT_ERROR_INVALID_ARGUMENT;
  if ((size_t)payload_len + VM2_SNAP_HEADER_BYTES != buf_size)
    return MT_ERROR_INVALID_ARGUMENT;

  uint64_t calc_sum = VM2_FNV_OFFSET;
  calc_sum = fnv_bytes(calc_sum, buf, 20U);
  calc_sum = fnv_bytes(calc_sum, buf + VM2_SNAP_HEADER_BYTES, payload_len);
  if (calc_sum != stored_sum)
    return MT_ERROR_INVALID_ARGUMENT;

  MtVm2State tmp = {0};
  tmp.program_hash = prog_hash;
  size_t off = VM2_SNAP_HEADER_BYTES;

  const uint64_t max_steps_resume = read_u64_le(buf + off);
  off += 8U;
  const uint64_t max_total_steps = read_u64_le(buf + off);
  off += 8U;
  if (max_steps_resume > (uint64_t)SIZE_MAX ||
      max_total_steps > (uint64_t)SIZE_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  tmp.sandbox.max_steps_per_resume = (size_t)max_steps_resume;
  tmp.sandbox.max_total_steps = (size_t)max_total_steps;
  tmp.sandbox.max_call_depth = read_u32_le(buf + off);
  off += 4U;
  tmp.sandbox.max_host_calls = read_u32_le(buf + off);
  off += 4U;
  tmp.sandbox.max_arrays = read_u32_le(buf + off);
  off += 4U;
  tmp.sandbox.max_array_cells = read_u32_le(buf + off);
  off += 4U;
  tmp.sandbox.allowed_caps = read_u32_le(buf + off);
  off += 4U;

  const uint32_t raw_status = read_u32_le(buf + off);
  off += 4U;
  const uint32_t raw_fault = read_u32_le(buf + off);
  off += 4U;
  if (!decode_status(raw_status, &tmp.status) ||
      !decode_fault(raw_fault, &tmp.fault))
    return MT_ERROR_INVALID_ARGUMENT;
  tmp.pc = read_u32_le(buf + off);
  off += 4U;
  tmp.reg_base = buf[off++];
  tmp.call_depth = buf[off++];
  tmp.array_count = buf[off++];
  tmp.wait_event_index = buf[off++];
  tmp.wait_event_dst_reg = buf[off++];
  const uint8_t reserved = buf[off++];
  tmp.array_cells_used = read_u16_le(buf + off);
  off += 2U;
  if (reserved != 0U)
    return MT_ERROR_INVALID_ARGUMENT;

  tmp.wait_frames_remaining = read_u64_le(buf + off);
  off += 8U;
  tmp.wait_ns_remaining = read_u64_le(buf + off);
  off += 8U;
  tmp.wait_event_hash = read_u64_le(buf + off);
  off += 8U;

  tmp.result = u64_bits_to_i64(read_u64_le(buf + off));
  off += 8U;
  tmp.yield_value = u64_bits_to_i64(read_u64_le(buf + off));
  off += 8U;
  const uint64_t last_steps = read_u64_le(buf + off);
  off += 8U;
  const uint64_t tot_steps = read_u64_le(buf + off);
  off += 8U;
  if (last_steps > (uint64_t)SIZE_MAX || tot_steps > (uint64_t)SIZE_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  tmp.last_resume_steps = (size_t)last_steps;
  tmp.total_steps = (size_t)tot_steps;
  tmp.total_host_calls = read_u64_le(buf + off);
  off += 8U;

  for (size_t i = 0U; i < MT_VM2_REGS_MAX; ++i) {
    tmp.regs[i] = u64_bits_to_i64(read_u64_le(buf + off));
    off += 8U;
  }

  const size_t expected_total = VM2_SNAP_HEADER_BYTES + VM2_SNAP_BODY_FIXED +
                                ((size_t)tmp.call_depth * 4U) +
                                ((size_t)tmp.array_count * 4U) +
                                ((size_t)tmp.array_cells_used * 8U);
  if (expected_total != buf_size)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!vm2_sandbox_valid(tmp.sandbox) || tmp.reg_base >= MT_VM2_REGS_MAX ||
      tmp.call_depth > MT_VM2_CALL_STACK_MAX ||
      tmp.call_depth > tmp.sandbox.max_call_depth ||
      tmp.array_count > MT_VM2_ARRAYS_MAX ||
      tmp.array_count > tmp.sandbox.max_arrays ||
      tmp.array_cells_used > MT_VM2_ARRAY_CELLS_MAX ||
      tmp.array_cells_used > tmp.sandbox.max_array_cells ||
      tmp.wait_event_dst_reg >= MT_VM2_REGS_MAX)
    return MT_ERROR_INVALID_ARGUMENT;

  for (size_t i = 0U; i < tmp.call_depth; ++i) {
    tmp.call_frames[i].return_pc = read_u16_le(buf + off);
    off += 2U;
    tmp.call_frames[i].prev_base = buf[off++];
    tmp.call_frames[i].ret_reg = buf[off++];
  }
  for (size_t i = 0U; i < tmp.array_count; ++i) {
    tmp.arrays[i].offset = read_u16_le(buf + off);
    off += 2U;
    tmp.arrays[i].length = read_u16_le(buf + off);
    off += 2U;
  }
  for (size_t i = 0U; i < tmp.array_cells_used; ++i) {
    tmp.array_cells[i] = u64_bits_to_i64(read_u64_le(buf + off));
    off += 8U;
  }

  if (!vm2_state_valid(&tmp, program))
    return MT_ERROR_INVALID_ARGUMENT;
  *vm = tmp;
  return MT_SUCCESS;
}

uint32_t mt_vm2_pc_line(const MtVm2Program *program, uint32_t pc) {
  if (!program || (size_t)pc >= program->length)
    return 0U;
  return program->code_lines[pc];
}

static void copy_name32(char dst[32], const char *src) {
  size_t i = 0U;
  while (i < 31U && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static bool has_breakpoint(MtVm2DebugSpec spec, uint32_t line) {
  if (line == 0U)
    return false;
  for (size_t i = 0U; i < spec.count && i < MT_VM2_BREAKPOINTS_MAX; ++i) {
    if (spec.lines[i] == line)
      return true;
  }
  return false;
}

static uint8_t resolve_func_for_pc(const MtVm2Program *program, uint32_t pc,
                                   char out_name[32]) {
  for (size_t i = 0U; i < program->func_count && i < MT_VM2_FUNCS_MAX; ++i) {
    const MtVm2FuncInfo fi = program->funcs[i];
    if (pc >= (uint32_t)fi.entry_pc && pc < (uint32_t)fi.end_pc) {
      copy_name32(out_name, fi.name);
      return (uint8_t)i;
    }
  }
  copy_name32(out_name, "<main>");
  return 0xFFU;
}

MtResult mt_vm2_debug_step(MtVm2State *vm, const MtVm2Program *program,
                           const MtVm2Context *ctx, MtVm2DebugSpec spec,
                           MtVm2DebugStop *out_stop) {
  if (out_stop)
    *out_stop = (MtVm2DebugStop){0};
  if (!vm || !vm2_program_struct_valid(program) || !vm2_ctx_valid(ctx) ||
      !vm2_state_valid(vm, program) || spec.count > MT_VM2_BREAKPOINTS_MAX ||
      !out_stop)
    return MT_ERROR_INVALID_ARGUMENT;
  if ((int)spec.mode < (int)MT_VM2_STEP_CONTINUE ||
      (int)spec.mode > (int)MT_VM2_STEP_OUT)
    return MT_ERROR_INVALID_ARGUMENT;
  if (vm->status == MT_VM2_STATUS_FINISHED) {
    out_stop->pc = vm->pc;
    out_stop->line = mt_vm2_pc_line(program, vm->pc);
    return MT_SUCCESS;
  }
  if (vm->status == MT_VM2_STATUS_FAULTED)
    return MT_ERROR_INVALID_ARGUMENT;

  vm->wait_frames_remaining = 0ULL;
  vm->wait_ns_remaining = 0ULL;
  vm->wait_event_hash = 0ULL;
  vm->wait_event_index = 0U;
  vm->wait_event_dst_reg = 0U;
  vm->status = MT_VM2_STATUS_READY;
  vm->fault = MT_VM2_FAULT_NONE;
  vm->last_resume_steps = 0U;

  const uint32_t start_line = mt_vm2_pc_line(program, vm->pc);
  const uint8_t start_depth = vm->call_depth;
  uint32_t prev_line = start_line;
  uint32_t returned_to_line = 0U;
  bool ran_any = false;
  size_t steps = 0U;
  const ExecEnv env = {
      .program = program, .ctx = ctx, .steps_in_slice = &steps};

  while (vm->status == MT_VM2_STATUS_READY &&
         (size_t)vm->pc < program->length) {
    const uint32_t cur_line = mt_vm2_pc_line(program, vm->pc);
    if (returned_to_line != 0U && cur_line != 0U &&
        cur_line != returned_to_line)
      returned_to_line = 0U;
    const bool on_return_tail =
        (returned_to_line != 0U && cur_line == returned_to_line);
    if (cur_line != 0U) {
      const bool bp_eligible = (!ran_any && vm->total_steps == 0U) ||
                               (ran_any && cur_line != prev_line);
      if (!on_return_tail && bp_eligible && has_breakpoint(spec, cur_line)) {
        out_stop->hit_breakpoint = true;
        out_stop->line = cur_line;
        out_stop->pc = vm->pc;
        return MT_SUCCESS;
      }
      if (ran_any && !on_return_tail) {
        bool stop_here = false;
        if (spec.mode == MT_VM2_STEP_INTO)
          stop_here = (cur_line != start_line || vm->call_depth != start_depth);
        else if (spec.mode == MT_VM2_STEP_OVER)
          stop_here = (vm->call_depth <= start_depth && cur_line != start_line);
        else if (spec.mode == MT_VM2_STEP_OUT)
          stop_here = (vm->call_depth < start_depth);
        if (stop_here) {
          out_stop->stepped = true;
          out_stop->line = cur_line;
          out_stop->pc = vm->pc;
          return MT_SUCCESS;
        }
      }
    }
    const uint8_t depth_before = vm->call_depth;
    const uint32_t ret_call_line =
        (depth_before > 0U && vm->call_frames[depth_before - 1U].return_pc > 0U)
            ? mt_vm2_pc_line(
                  program,
                  (uint32_t)vm->call_frames[depth_before - 1U].return_pc - 1U)
            : 0U;
    const MtResult er = vm2_exec_one(vm, env);
    ran_any = true;
    if (vm->call_depth < depth_before)
      returned_to_line = ret_call_line;
    if (cur_line != 0U)
      prev_line = cur_line;
    if (er != MT_SUCCESS) {
      const uint32_t fault_pc = vm->pc > 0U ? vm->pc - 1U : 0U;
      out_stop->pc = fault_pc;
      out_stop->line = mt_vm2_pc_line(program, fault_pc);
      return er;
    }
  }

  if (vm->status == MT_VM2_STATUS_READY) {
    vm->result = 0;
    vm->status = MT_VM2_STATUS_FINISHED;
  }
  out_stop->pc = vm->pc;
  out_stop->line = mt_vm2_pc_line(program, vm->pc);
  return MT_SUCCESS;
}

size_t mt_vm2_debug_stack(const MtVm2State *vm, const MtVm2Program *program,
                          MtVm2StackFrame *out_frames, size_t max_frames) {
  if (!vm || !vm2_program_struct_valid(program) ||
      !vm2_state_valid(vm, program) || !out_frames || max_frames == 0U)
    return 0U;
  size_t count = 0U;
  const uint32_t top_pc = (vm->status == MT_VM2_STATUS_FAULTED && vm->pc > 0U)
                              ? vm->pc - 1U
                              : vm->pc;
  MtVm2StackFrame top = {
      .line = mt_vm2_pc_line(program, top_pc),
      .pc = top_pc,
      .reg_base = vm->reg_base,
  };
  top.func_idx = resolve_func_for_pc(program, top_pc, top.name);
  out_frames[count++] = top;

  for (size_t i = vm->call_depth; i > 0U && count < max_frames; --i) {
    const MtVm2CallFrame cf = vm->call_frames[i - 1U];
    if ((size_t)cf.return_pc == program->length)
      continue;
    const uint32_t call_pc =
        cf.return_pc > 0U ? (uint32_t)cf.return_pc - 1U : 0U;
    MtVm2StackFrame fr = {
        .line = mt_vm2_pc_line(program, call_pc),
        .pc = call_pc,
        .reg_base = cf.prev_base,
    };
    fr.func_idx = resolve_func_for_pc(program, call_pc, fr.name);
    out_frames[count++] = fr;
  }
  return count;
}

size_t mt_vm2_debug_locals(const MtVm2State *vm, const MtVm2Program *program,
                           uint8_t frame_index, MtVm2VarWatch *out_vars,
                           size_t max_vars) {
  if (!vm || !vm2_program_struct_valid(program) ||
      !vm2_state_valid(vm, program) || !out_vars || max_vars == 0U)
    return 0U;
  MtVm2StackFrame frames[MT_VM2_CALL_STACK_MAX + 1U];
  const size_t nframes =
      mt_vm2_debug_stack(vm, program, frames, MT_VM2_CALL_STACK_MAX + 1U);
  if ((size_t)frame_index >= nframes)
    return 0U;
  const MtVm2StackFrame fr = frames[frame_index];
  size_t written = 0U;
  for (size_t i = 0U;
       i < program->local_count && i < MT_VM2_LOCALS_MAX && written < max_vars;
       ++i) {
    const MtVm2LocalInfo loc = program->locals[i];
    if (loc.func_index != fr.func_idx)
      continue;
    const size_t abs_reg = (size_t)fr.reg_base + (size_t)loc.reg;
    if (abs_reg >= MT_VM2_REGS_MAX)
      continue;
    MtVm2VarWatch w = {
        .type = loc.type,
        .value = vm->regs[abs_reg],
        .reg = loc.reg,
    };
    copy_name32(w.name, loc.name);
    out_vars[written++] = w;
  }
  return written;
}
