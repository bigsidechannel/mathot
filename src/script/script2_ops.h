/* Private Script 2.0 execution primitives shared by VM and generated C23. */
#ifndef MATHOT_SCRIPT2_OPS_H
#define MATHOT_SCRIPT2_OPS_H
#include <limits.h>
#include <mathot/script_vm.h>
enum : uint64_t {
  VM2_FNV_OFFSET = 14695981039346656037ULL,
  VM2_FNV_PRIME = 1099511628211ULL
};

static inline uint64_t fnv_u8(uint64_t h, uint8_t byte) {
  h ^= (uint64_t)byte;
  h *= VM2_FNV_PRIME;
  return h;
}

static inline uint64_t fnv_u16_le(uint64_t h, uint16_t v) {
  h = fnv_u8(h, (uint8_t)((uint32_t)v & 0xFFU));
  h = fnv_u8(h, (uint8_t)(((uint32_t)v >> 8U) & 0xFFU));
  return h;
}

static inline uint64_t fnv_u32_le(uint64_t h, uint32_t v) {
  for (uint32_t i = 0U; i < 4U; ++i)
    h = fnv_u8(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
  return h;
}

static inline uint64_t fnv_u64_le(uint64_t h, uint64_t v) {
  for (uint32_t i = 0U; i < 8U; ++i)
    h = fnv_u8(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
  return h;
}

static inline uint64_t fnv_bytes(uint64_t h, const uint8_t *data, size_t len) {
  for (size_t i = 0U; i < len; ++i)
    h = fnv_u8(h, data[i]);
  return h;
}

static inline uint64_t fnv_cstr(uint64_t h, const char *s) {
  size_t i = 0U;
  while (s[i] != '\0') {
    h = fnv_u8(h, (uint8_t)s[i]);
    ++i;
  }
  return fnv_u8(h, 0U);
}

static inline uint64_t hash_cstr(const char *s) {
  return fnv_cstr(VM2_FNV_OFFSET, s);
}

static inline bool safe_add_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if ((rhs > 0 && lhs > INT64_MAX - rhs) || (rhs < 0 && lhs < INT64_MIN - rhs))
    return false;
  *out = lhs + rhs;
  return true;
}

static inline bool safe_sub_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if ((rhs < 0 && lhs > INT64_MAX + rhs) || (rhs > 0 && lhs < INT64_MIN + rhs))
    return false;
  *out = lhs - rhs;
  return true;
}

static inline bool safe_mul_i64(int64_t lhs, int64_t rhs, int64_t *out) {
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

static inline bool safe_div_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (rhs == 0 || (lhs == INT64_MIN && rhs == -1))
    return false;
  *out = lhs / rhs;
  return true;
}

static inline bool safe_mod_i64(int64_t lhs, int64_t rhs, int64_t *out) {
  if (rhs == 0 || (lhs == INT64_MIN && rhs == -1))
    return false;
  *out = lhs % rhs;
  return true;
}

static inline bool safe_neg_i64(int64_t val, int64_t *out) {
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

static inline U128 mul_u64_u64(U64Pair ops) {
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

static inline uint64_t abs_i64_to_u64(int64_t v) {
  if (v >= 0)
    return (uint64_t)v;
  return (uint64_t)(-(v + 1)) + 1ULL;
}

static inline bool apply_sign_u64(uint64_t mag, bool neg, int64_t *out) {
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

static inline bool safe_fixed_mul_i64(int64_t lhs, int64_t rhs, int64_t *out) {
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

static inline bool safe_fixed_div_i64(int64_t lhs, int64_t rhs, int64_t *out) {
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

static inline MtResult vm2_fault(MtVm2State *vm, MtVm2Fault reason,
                                 MtResult err) {
  vm->status = MT_VM2_STATUS_FAULTED;
  vm->fault = reason;
  return err;
}

static inline bool vm2_reg_index(const MtVm2State *vm, uint8_t reg,
                                 size_t *out_abs) {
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

static inline MtResult vm2_begin(MtVm2State *vm, size_t *steps) {
  if (*steps >= vm->sandbox.max_steps_per_resume)
    return vm2_fault(vm, MT_VM2_FAULT_STEP_BUDGET, MT_ERROR_INVALID_ARGUMENT);
  if (vm->sandbox.max_total_steps > 0U &&
      vm->total_steps >= vm->sandbox.max_total_steps)
    return vm2_fault(vm, MT_VM2_FAULT_STEP_BUDGET, MT_ERROR_INVALID_ARGUMENT);

  ++vm->pc;
  ++(*steps);
  ++vm->total_steps;
  ++vm->last_resume_steps;

  return MT_SUCCESS;
}

static inline MtResult vm2_halt(MtVm2State *vm, uint8_t a) {
  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->result = vm->regs[ra];
  vm->status = MT_VM2_STATUS_FINISHED;
  return MT_SUCCESS;
}

static inline MtResult vm2_load_k(MtVm2State *vm, const MtVm2Program *program,
                                  MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->const_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = program->consts[bx];
  return MT_SUCCESS;
}

static inline MtResult vm2_load_i16(MtVm2State *vm, MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;

  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t imm = (bx <= 32767U) ? (int64_t)bx : (int64_t)bx - 65536LL;
  vm->regs[ra] = imm;
  return MT_SUCCESS;
}

static inline MtResult vm2_mov(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = vm->regs[rb];
  return MT_SUCCESS;
}

static inline MtResult vm2_arithmetic(MtVm2State *vm, MtVm2Op op,
                                      MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;
  const uint8_t c = operands.c;

  size_t ra = 0U;
  size_t rb = 0U;
  size_t rc = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
      !vm2_reg_index(vm, c, &rc))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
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

static inline MtResult vm2_neg(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (!safe_neg_i64(vm->regs[rb], &vm->regs[ra]))
    return vm2_fault(vm, MT_VM2_FAULT_ARITHMETIC, MT_ERROR_INVALID_ARGUMENT);
  return MT_SUCCESS;
}

static inline MtResult vm2_itof(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (!safe_mul_i64(vm->regs[rb], (int64_t)MT_VM2_FIXED_SCALE, &vm->regs[ra]))
    return vm2_fault(vm, MT_VM2_FAULT_ARITHMETIC, MT_ERROR_INVALID_ARGUMENT);
  return MT_SUCCESS;
}

static inline MtResult vm2_ftoi(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = vm->regs[rb] / (int64_t)MT_VM2_FIXED_SCALE;
  return MT_SUCCESS;
}

static inline MtResult vm2_compare(MtVm2State *vm, MtVm2Op op,
                                   MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;
  const uint8_t c = operands.c;

  size_t ra = 0U;
  size_t rb = 0U;
  size_t rc = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
      !vm2_reg_index(vm, c, &rc))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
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

static inline MtResult vm2_not(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;
  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = (vm->regs[rb] == 0) ? 1 : 0;
  return MT_SUCCESS;
}

static inline MtResult vm2_jmp(MtVm2State *vm, const MtVm2Program *program,
                               uint16_t bx) {
  if ((size_t)bx >= program->length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->pc = (uint32_t)bx;
  return MT_SUCCESS;
}

static inline MtResult vm2_jz(MtVm2State *vm, const MtVm2Program *program,
                              MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (vm->regs[ra] == 0)
    vm->pc = (uint32_t)bx;
  return MT_SUCCESS;
}

static inline MtResult vm2_jnz(MtVm2State *vm, const MtVm2Program *program,
                               MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (vm->regs[ra] != 0)
    vm->pc = (uint32_t)bx;
  return MT_SUCCESS;
}

static inline MtResult vm2_call(MtVm2State *vm, const MtVm2Program *program,
                                MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  if ((size_t)bx >= program->length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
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

static inline MtResult vm2_ret(MtVm2State *vm, const MtVm2Program *program,
                               uint8_t a) {
  size_t ra = 0U;

  if (vm->call_depth == 0U || !vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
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

static inline MtResult vm2_arr_new(MtVm2State *vm, MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;

  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (bx == 0U || bx > MT_VM2_ARRAY_LEN_MAX)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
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

static inline MtResult vm2_arr_get(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;
  const uint8_t c = operands.c;

  size_t ra = 0U;
  size_t rb = 0U;
  size_t rc = 0U;

  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
      !vm2_reg_index(vm, c, &rc))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t h = vm->regs[rb];
  const int64_t idx = vm->regs[rc];
  if (h < 0 || (uint64_t)h >= vm->array_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const MtVm2ArrayDesc desc = vm->arrays[h];
  if (idx < 0 || (uint64_t)idx >= desc.length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = vm->array_cells[(size_t)desc.offset + (size_t)idx];
  return MT_SUCCESS;
}

static inline MtResult vm2_arr_set(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;
  const uint8_t c = operands.c;

  size_t ra = 0U;
  size_t rb = 0U;
  size_t rc = 0U;

  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb) ||
      !vm2_reg_index(vm, c, &rc))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t h = vm->regs[ra];
  const int64_t idx = vm->regs[rb];
  if (h < 0 || (uint64_t)h >= vm->array_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const MtVm2ArrayDesc desc = vm->arrays[h];
  if (idx < 0 || (uint64_t)idx >= desc.length)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->array_cells[(size_t)desc.offset + (size_t)idx] = vm->regs[rc];
  return MT_SUCCESS;
}

static inline MtResult vm2_arr_len(MtVm2State *vm, MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;

  size_t ra = 0U;
  size_t rb = 0U;

  if (!vm2_reg_index(vm, a, &ra) || !vm2_reg_index(vm, b, &rb))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t h = vm->regs[rb];
  if (h < 0 || (uint64_t)h >= vm->array_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->regs[ra] = (int64_t)vm->arrays[h].length;
  return MT_SUCCESS;
}

static inline MtResult vm2_host_call(MtVm2State *vm, const MtVm2Context *ctx,
                                     MtVm2InstrAbc operands) {
  const uint8_t a = operands.a;
  const uint8_t b = operands.b;
  const uint8_t c = operands.c;

  size_t ra = 0U;

  if (!ctx || !ctx->hosts || (size_t)b >= ctx->host_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const MtVm2HostBinding host = ctx->hosts[b];
  if (!host.fn || (size_t)c != host.arity || host.arity > MT_VM2_HOST_ARITY_MAX)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if (!vm2_reg_index(vm, a, &ra) || ra + (size_t)c > MT_VM2_REGS_MAX)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  if ((host.required_caps & ~vm->sandbox.allowed_caps) != 0U)
    return vm2_fault(vm, MT_VM2_FAULT_CAPABILITY_DENIED, MT_ERROR_UNSUPPORTED);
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

static inline MtResult vm2_yield(MtVm2State *vm, uint8_t a) {
  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->yield_value = vm->regs[ra];
  vm->status = MT_VM2_STATUS_YIELDED;
  return MT_SUCCESS;
}

static inline MtResult vm2_wait_frames(MtVm2State *vm, uint8_t a) {
  size_t ra = 0U;

  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t n = vm->regs[ra];
  if (n < 0)
    return vm2_fault(vm, MT_VM2_FAULT_INVALID_WAIT, MT_ERROR_INVALID_ARGUMENT);
  if (n > 0) {
    vm->wait_frames_remaining = (uint64_t)n;
    vm->status = MT_VM2_STATUS_WAIT_FRAMES;
  }
  return MT_SUCCESS;
}

static inline MtResult vm2_wait_us(MtVm2State *vm, uint8_t a) {
  size_t ra = 0U;

  if (!vm2_reg_index(vm, a, &ra))
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  const int64_t us = vm->regs[ra];
  if (us < 0 || (uint64_t)us > UINT64_MAX / 1000ULL)
    return vm2_fault(vm, MT_VM2_FAULT_INVALID_WAIT, MT_ERROR_INVALID_ARGUMENT);
  if (us > 0) {
    vm->wait_ns_remaining = (uint64_t)us * 1000ULL;
    vm->status = MT_VM2_STATUS_WAIT_TIME;
  }
  return MT_SUCCESS;
}

static inline MtResult vm2_await_event(MtVm2State *vm,
                                       const MtVm2Program *program,
                                       MtVm2InstrAbx operands) {
  const uint8_t a = operands.a;
  const uint16_t bx = operands.bx;

  size_t ra = 0U;
  if (!vm2_reg_index(vm, a, &ra) || (size_t)bx >= program->string_count)
    return vm2_fault(vm, MT_VM2_FAULT_OUT_OF_BOUNDS, MT_ERROR_INVALID_ARGUMENT);
  vm->wait_event_index = (uint8_t)bx;
  vm->wait_event_dst_reg = (uint8_t)ra;
  vm->wait_event_hash = hash_cstr(program->strings[bx]);
  vm->status = MT_VM2_STATUS_WAIT_EVENT;
  return MT_SUCCESS;
}

typedef MtResult (*MtScriptSlice)(MtVm2State *, ExecEnv);
MtResult mt_script2_run_call(MtVm2State *vm, const MtVm2Program *program,
                             const MtVm2Context *ctx, MtVm2Sandbox sandbox,
                             MtVm2CallSpec call, MtScriptSlice run);
MtResult mt_script2_run_resume(MtVm2State *vm, const MtVm2Program *program,
                               const MtVm2Context *ctx, MtScriptSlice run);
MtResult mt_script2_run_tick(MtVm2State *vm, const MtVm2Program *program,
                             const MtVm2Context *ctx, MtVm2TickInput tick,
                             MtScriptSlice run);
MtResult mt_script2_run_signal(MtVm2State *vm, const MtVm2Program *program,
                               const MtVm2Context *ctx, MtVm2Event event,
                               bool *out_delivered, MtScriptSlice run);
#endif
