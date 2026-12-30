#include <limits.h>
#include <mathot/script_vm.h>
#include <stdio.h>
#include <stdlib.h>

static bool safe_add_i64(int64_t a, int64_t b, int64_t *out) {
  if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b))
    return false;
  *out = a + b;
  return true;
}

static bool safe_sub_i64(int64_t a, int64_t b, int64_t *out) {
  if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b))
    return false;
  *out = a - b;
  return true;
}

static bool safe_mul_i64(int64_t a, int64_t b, int64_t *out) {
  if (a == 0 || b == 0) {
    *out = 0;
    return true;
  }
  if (a == -1 && b == INT64_MIN)
    return false;
  if (b == -1 && a == INT64_MIN)
    return false;
  if (a > 0) {
    if (b > 0) {
      if (a > INT64_MAX / b)
        return false;
    } else if (b < INT64_MIN / a) {
      return false;
    }
  } else {
    if (b > 0) {
      if (a < INT64_MIN / b)
        return false;
    } else if (a < INT64_MAX / b) {
      return false;
    }
  }
  *out = a * b;
  return true;
}

MtResult mt_vm_run_ctx(MtVmProgram program, const MtVmContext *ctx,
                       MtVmResult *out) {
  if (program.code == NULL || program.length == 0 || program.max_steps == 0 ||
      out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (ctx && ((ctx->host_count > 0 && ctx->hosts == NULL) ||
              ctx->host_count > MT_SCRIPT_MAX_HOSTS ||
              (ctx->initial_var_count > 0 && ctx->initial_vars == NULL))) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  int64_t stack[MT_VM_STACK_MAX] = {0};
  size_t call_stack[MT_VM_CALL_STACK_MAX] = {0};
  size_t sp = 0;
  size_t csp = 0;
  MtVmResult res = {0};
  if (ctx && ctx->initial_vars) {
    const size_t n = ctx->initial_var_count < MT_VM_VARS_MAX
                         ? ctx->initial_var_count
                         : MT_VM_VARS_MAX;
    for (size_t i = 0; i < n; ++i)
      res.vars[i] = ctx->initial_vars[i];
  }
  size_t pc = 0;

  while (pc < program.length) {
    if (res.steps_executed >= program.max_steps)
      return MT_ERROR_INVALID_ARGUMENT;
    const MtVmInstr ins = program.code[pc++];
    ++res.steps_executed;

    switch (ins.op) {
    case MT_VM_HALT:
      res.top = sp > 0 ? stack[sp - 1] : 0;
      *out = res;
      return MT_SUCCESS;
    case MT_VM_PUSH:
      if (sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp++] = ins.operand;
      break;
    case MT_VM_DUP:
      if (sp < 1 || sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp] = stack[sp - 1];
      ++sp;
      break;
    case MT_VM_POP:
      if (sp < 1)
        return MT_ERROR_INVALID_ARGUMENT;
      --sp;
      break;
    case MT_VM_NOT:
      if (sp < 1)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp - 1] = stack[sp - 1] == 0 ? 1 : 0;
      break;
    case MT_VM_NEG:
      if (sp < 1 || stack[sp - 1] == INT64_MIN)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp - 1] = -stack[sp - 1];
      break;
    case MT_VM_ADD:
    case MT_VM_SUB:
    case MT_VM_MUL:
    case MT_VM_DIV:
    case MT_VM_MOD:
    case MT_VM_LT:
    case MT_VM_EQ:
    case MT_VM_NE:
    case MT_VM_GT:
    case MT_VM_LE:
    case MT_VM_GE:
    case MT_VM_AND:
    case MT_VM_OR: {
      if (sp < 2)
        return MT_ERROR_INVALID_ARGUMENT;
      const int64_t b = stack[--sp];
      const int64_t a = stack[--sp];
      int64_t val = 0;
      if (ins.op == MT_VM_ADD) {
        if (!safe_add_i64(a, b, &val))
          return MT_ERROR_INVALID_ARGUMENT;
      } else if (ins.op == MT_VM_SUB) {
        if (!safe_sub_i64(a, b, &val))
          return MT_ERROR_INVALID_ARGUMENT;
      } else if (ins.op == MT_VM_MUL) {
        if (!safe_mul_i64(a, b, &val))
          return MT_ERROR_INVALID_ARGUMENT;
      } else if (ins.op == MT_VM_DIV) {
        if (b == 0 || (a == INT64_MIN && b == -1))
          return MT_ERROR_INVALID_ARGUMENT;
        val = a / b;
      } else if (ins.op == MT_VM_MOD) {
        if (b == 0 || (a == INT64_MIN && b == -1))
          return MT_ERROR_INVALID_ARGUMENT;
        val = a % b;
      } else if (ins.op == MT_VM_LT)
        val = a < b ? 1 : 0;
      else if (ins.op == MT_VM_EQ)
        val = a == b ? 1 : 0;
      else if (ins.op == MT_VM_NE)
        val = a != b ? 1 : 0;
      else if (ins.op == MT_VM_GT)
        val = a > b ? 1 : 0;
      else if (ins.op == MT_VM_LE)
        val = a <= b ? 1 : 0;
      else if (ins.op == MT_VM_GE)
        val = a >= b ? 1 : 0;
      else if (ins.op == MT_VM_AND)
        val = (a != 0 && b != 0) ? 1 : 0;
      else
        val = (a != 0 || b != 0) ? 1 : 0;
      stack[sp++] = val;
      break;
    }
    case MT_VM_LOAD:
      if (ins.operand < 0 || ins.operand >= MT_VM_VARS_MAX ||
          sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp++] = res.vars[ins.operand];
      break;
    case MT_VM_STORE:
      if (ins.operand < 0 || ins.operand >= MT_VM_VARS_MAX || sp < 1)
        return MT_ERROR_INVALID_ARGUMENT;
      res.vars[ins.operand] = stack[--sp];
      break;
    case MT_VM_JMP:
      if (ins.operand < 0 || (size_t)ins.operand >= program.length)
        return MT_ERROR_INVALID_ARGUMENT;
      pc = (size_t)ins.operand;
      break;
    case MT_VM_JZ: {
      if (sp < 1 || ins.operand < 0 || (size_t)ins.operand >= program.length)
        return MT_ERROR_INVALID_ARGUMENT;
      const int64_t cond = stack[--sp];
      if (cond == 0)
        pc = (size_t)ins.operand;
      break;
    }
    case MT_VM_CALL:
      if (csp >= MT_VM_CALL_STACK_MAX || ins.operand < 0 ||
          (size_t)ins.operand >= program.length)
        return MT_ERROR_INVALID_ARGUMENT;
      call_stack[csp++] = pc;
      pc = (size_t)ins.operand;
      break;
    case MT_VM_RET:
      if (csp < 1)
        return MT_ERROR_INVALID_ARGUMENT;
      pc = call_stack[--csp];
      break;
    case MT_VM_HOST_CALL: {
      if (!ctx || !ctx->hosts || ins.operand < 0 ||
          (size_t)ins.operand >= ctx->host_count)
        return MT_ERROR_INVALID_ARGUMENT;
      const MtVmHostBinding host = ctx->hosts[ins.operand];
      if (!host.fn || sp < host.arity)
        return MT_ERROR_INVALID_ARGUMENT;
      int64_t args[16] = {0};
      if (host.arity > 16)
        return MT_ERROR_INVALID_ARGUMENT;
      sp -= host.arity;
      for (size_t i = 0; i < host.arity; ++i)
        args[i] = stack[sp + i];
      int64_t ret = 0;
      const MtResult hr = host.fn(ctx->user_data, args, host.arity, &ret);
      if (hr != MT_SUCCESS)
        return hr;
      if (sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp++] = ret;
      break;
    }
    default:
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  res.top = sp > 0 ? stack[sp - 1] : 0;
  *out = res;
  return MT_SUCCESS;
}

MtResult mt_vm_run(MtVmProgram program, MtVmResult *out) {
  return mt_vm_run_ctx(program, NULL, out);
}

MtResult mt_hotreload_check(const char *path, MtFileStamp *stamp,
                            bool *out_changed) {
  if (path == NULL || path[0] == '\0' || stamp == NULL || out_changed == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  FILE *fp = fopen(path, "rb");
  if (fp == NULL)
    return MT_ERROR_IO;

  uint64_t hash = 14695981039346656037ULL;
  size_t total = 0;
  uint8_t buf[1024];
  for (;;) {
    const size_t n = fread(buf, 1, sizeof(buf), fp);
    for (size_t i = 0; i < n; ++i) {
      hash ^= (uint64_t)buf[i];
      hash *= 1099511628211ULL;
    }
    total += n;
    if (n < sizeof(buf))
      break;
  }
  const int err = ferror(fp);
  (void)fclose(fp);
  if (err != 0)
    return MT_ERROR_IO;

  const bool changed =
      !stamp->valid || stamp->hash != hash || stamp->size != total;
  *stamp = (MtFileStamp){.hash = hash, .size = total, .valid = true};
  *out_changed = changed;
  return MT_SUCCESS;
}
