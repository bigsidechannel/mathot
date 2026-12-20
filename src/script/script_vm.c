#include <mathot/script_vm.h>
#include <stdio.h>
#include <stdlib.h>

MtResult mt_vm_run(MtVmProgram program, MtVmResult *out) {
  if (program.code == NULL || program.length == 0 || program.max_steps == 0 ||
      out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  int64_t stack[MT_VM_STACK_MAX] = {0};
  size_t sp = 0;
  MtVmResult res = {0};
  size_t pc = 0;

  while (pc < program.length) {
    if (res.steps_executed >= program.max_steps)
      return MT_ERROR_INVALID_ARGUMENT;
    const MtVmInstr ins = program.code[pc++];
    ++res.steps_executed;

    if (ins.op == MT_VM_HALT) {
      res.top = sp > 0 ? stack[sp - 1] : 0;
      *out = res;
      return MT_SUCCESS;
    }
    if (ins.op == MT_VM_PUSH) {
      if (sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp++] = ins.operand;
    } else if (ins.op == MT_VM_ADD || ins.op == MT_VM_SUB ||
               ins.op == MT_VM_MUL || ins.op == MT_VM_LT) {
      if (sp < 2)
        return MT_ERROR_INVALID_ARGUMENT;
      const int64_t b = stack[--sp];
      const int64_t a = stack[--sp];
      int64_t val = 0;
      if (ins.op == MT_VM_ADD)
        val = a + b;
      else if (ins.op == MT_VM_SUB)
        val = a - b;
      else if (ins.op == MT_VM_MUL)
        val = a * b;
      else
        val = a < b ? 1 : 0;
      stack[sp++] = val;
    } else if (ins.op == MT_VM_LOAD) {
      if (ins.operand < 0 || ins.operand >= MT_VM_VARS_MAX ||
          sp >= MT_VM_STACK_MAX)
        return MT_ERROR_INVALID_ARGUMENT;
      stack[sp++] = res.vars[ins.operand];
    } else if (ins.op == MT_VM_STORE) {
      if (ins.operand < 0 || ins.operand >= MT_VM_VARS_MAX || sp < 1)
        return MT_ERROR_INVALID_ARGUMENT;
      res.vars[ins.operand] = stack[--sp];
    } else if (ins.op == MT_VM_JMP) {
      if (ins.operand < 0 || (size_t)ins.operand >= program.length)
        return MT_ERROR_INVALID_ARGUMENT;
      pc = (size_t)ins.operand;
    } else if (ins.op == MT_VM_JZ) {
      if (sp < 1 || ins.operand < 0 || (size_t)ins.operand >= program.length)
        return MT_ERROR_INVALID_ARGUMENT;
      const int64_t cond = stack[--sp];
      if (cond == 0)
        pc = (size_t)ins.operand;
    } else {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  res.top = sp > 0 ? stack[sp - 1] : 0;
  *out = res;
  return MT_SUCCESS;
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
