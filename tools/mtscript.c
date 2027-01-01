#include <mathot/editor_rules.h>
#include <mathot/editor_script.h>
#include <mathot/log.h>
#include <mathot/script_vm.h>

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { SCRIPT2_FRONTEND_MAX_SOURCE = 1024 * 1024 };

static char g_source[SCRIPT2_FRONTEND_MAX_SOURCE + 1U];

static int read_source(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) {
    fprintf(stderr, "error: cannot open '%s': %s\n", path, strerror(errno));
    return -1;
  }
  size_t len = 0U;
  while (len < (size_t)SCRIPT2_FRONTEND_MAX_SOURCE) {
    const size_t n =
        fread(g_source + len, 1U, (size_t)SCRIPT2_FRONTEND_MAX_SOURCE - len, f);
    len += n;
    if (n == 0U)
      break;
  }
  if (ferror(f)) {
    fprintf(stderr, "error: failed to read '%s'\n", path);
    fclose(f);
    return -1;
  }
  const int extra = fgetc(f);
  if (extra != EOF) {
    fprintf(stderr, "error: source exceeds %u byte limit\n",
            (unsigned)SCRIPT2_FRONTEND_MAX_SOURCE);
    fclose(f);
    return -1;
  }
  if (ferror(f)) {
    fprintf(stderr, "error: failed to read '%s'\n", path);
    fclose(f);
    return -1;
  }
  fclose(f);
  if (len == 0U) {
    fprintf(stderr, "error: source is empty\n");
    return -1;
  }
  if (memchr(g_source, '\0', len) != NULL) {
    fprintf(stderr, "error: source contains an embedded NUL byte\n");
    return -1;
  }
  g_source[len] = '\0';
  return 0;
}

static void print_c_string(FILE *out, const char *s, size_t max_len) {
  size_t n = 0U;
  while (n < max_len && s[n] != '\0')
    ++n;
  fputc('"', out);
  for (size_t i = 0U; i < n; ++i) {
    const unsigned char c = (unsigned char)s[i];
    switch (c) {
    case '\\':
      fputs("\\\\", out);
      break;
    case '"':
      fputs("\\\"", out);
      break;
    case '\n':
      fputs("\\n", out);
      break;
    case '\r':
      fputs("\\r", out);
      break;
    case '\t':
      fputs("\\t", out);
      break;
    default:
      if (c >= 0x20U && c < 0x7FU)
        fputc((int)c, out);
      else
        fprintf(out, "\\%03o", (unsigned)c);
      break;
    }
  }
  fputc('"', out);
}

static void print_i64(FILE *out, int64_t v) {
  if (v == INT64_MIN) {
    fputs("INT64_MIN", out);
  } else if (v == INT64_MAX) {
    fputs("INT64_MAX", out);
  } else if (v < 0) {
    const uint64_t mag = (uint64_t)(-(v + 1)) + 1ULL;
    fprintf(out, "(-INT64_C(%" PRIu64 "))", mag);
  } else {
    fprintf(out, "INT64_C(%" PRIu64 ")", (uint64_t)v);
  }
}

static const char *vm2_type_name(MtVm2Type t) {
  switch (t) {
  case MT_VM2_TYPE_INT:
    return "MT_VM2_TYPE_INT";
  case MT_VM2_TYPE_BOOL:
    return "MT_VM2_TYPE_BOOL";
  case MT_VM2_TYPE_FIXED:
    return "MT_VM2_TYPE_FIXED";
  case MT_VM2_TYPE_ARRAY:
    return "MT_VM2_TYPE_ARRAY";
  case MT_VM2_TYPE_STRUCT:
    return "MT_VM2_TYPE_STRUCT";
  default:
    return NULL;
  }
}

static void print_type(FILE *out, MtVm2Type t) {
  const char *name = vm2_type_name(t);
  if (name)
    fputs(name, out);
  else
    fprintf(out, "(MtVm2Type)%d", (int)t);
}

static void print_program(FILE *out, const MtVm2Program *p) {
  fputs("static const MtVm2Program aot_program = {\n", out);

  fputs("  .code = {\n", out);
  if (p->length == 0U) {
    fputs("    0U,\n", out);
  } else {
    for (size_t i = 0U; i < p->length; ++i) {
      const uint32_t w = p->code[i];
      fprintf(out, "    UINT32_C(%" PRIu32 "),\n", w);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .length = (size_t)%zu,\n", p->length);

  fputs("  .consts = {\n", out);
  if (p->const_count == 0U) {
    fputs("    INT64_C(0),\n", out);
  } else {
    for (size_t i = 0U; i < p->const_count; ++i) {
      fputs("    ", out);
      print_i64(out, p->consts[i]);
      fputs(",\n", out);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .const_count = (size_t)%zu,\n", p->const_count);

  fputs("  .strings = {\n", out);
  if (p->string_count == 0U) {
    fputs("    \"\",\n", out);
  } else {
    for (size_t i = 0U; i < p->string_count; ++i) {
      fputs("    ", out);
      print_c_string(out, p->strings[i], sizeof(p->strings[i]));
      fputs(",\n", out);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .string_count = (size_t)%zu,\n", p->string_count);

  fputs("  .vars = {\n", out);
  if (p->var_count == 0U) {
    fputs("    {.name = {0}},\n", out);
  } else {
    for (size_t i = 0U; i < p->var_count; ++i) {
      const MtVm2VarInfo *v = &p->vars[i];
      fputs("    {.name = ", out);
      print_c_string(out, v->name, sizeof(v->name));
      fputs(", .type = ", out);
      print_type(out, v->type);
      fprintf(out, ", .reg = %uU, .struct_id = %uU, .elem_type = %uU},\n",
              (unsigned)v->reg, (unsigned)v->struct_id, (unsigned)v->elem_type);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .var_count = (size_t)%zu,\n", p->var_count);

  fprintf(out, "  .program_hash = UINT64_C(%" PRIu64 "),\n", p->program_hash);

  fputs("  .code_lines = {\n", out);
  if (p->length == 0U) {
    fputs("    0U,\n", out);
  } else {
    for (size_t i = 0U; i < p->length; ++i)
      fprintf(out, "    %" PRIu32 "U,\n", p->code_lines[i]);
  }
  fputs("  },\n", out);

  fputs("  .funcs = {\n", out);
  if (p->func_count == 0U) {
    fputs("    {.name = {0}},\n", out);
  } else {
    for (size_t i = 0U; i < p->func_count; ++i) {
      const MtVm2FuncInfo *fn = &p->funcs[i];
      fputs("    {.name = ", out);
      print_c_string(out, fn->name, sizeof(fn->name));
      fprintf(out,
              ", .entry_pc = %uU, .end_pc = %uU, .decl_line = %" PRIu32
              "U, .param_count = %uU, .param_types = {",
              (unsigned)fn->entry_pc, (unsigned)fn->end_pc, fn->decl_line,
              (unsigned)fn->param_count);
      if (fn->param_count == 0U) {
        fputs("0", out);
      } else {
        const size_t n =
            (size_t)fn->param_count <= 8U ? (size_t)fn->param_count : 8U;
        for (size_t j = 0U; j < n; ++j) {
          if (j > 0U)
            fputs(", ", out);
          print_type(out, fn->param_types[j]);
        }
      }
      fputs("}, .return_type = ", out);
      print_type(out, fn->return_type);
      fputs("},\n", out);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .func_count = (size_t)%zu,\n", p->func_count);

  fputs("  .locals = {\n", out);
  if (p->local_count == 0U) {
    fputs("    {.name = {0}},\n", out);
  } else {
    for (size_t i = 0U; i < p->local_count; ++i) {
      const MtVm2LocalInfo *l = &p->locals[i];
      fputs("    {.name = ", out);
      print_c_string(out, l->name, sizeof(l->name));
      fputs(", .type = ", out);
      print_type(out, l->type);
      fprintf(out, ", .reg = %uU, .func_index = %uU, .elem_type = %uU},\n",
              (unsigned)l->reg, (unsigned)l->func_index,
              (unsigned)l->elem_type);
    }
  }
  fputs("  },\n", out);
  fprintf(out, "  .local_count = (size_t)%zu,\n", p->local_count);

  fputs("};\n", out);
}

static void emit_op(FILE *out, uint32_t word) {
  const MtVm2InstrAbc i = mt_vm2_decode_abc(word);
  const unsigned a = i.a, b = i.b, c = i.c, bx = word >> 16U;
  switch (i.op) {
  case MT_VM2_HALT:
    fprintf(out, "    r = vm2_halt(vm, %uU);\n", a);
    break;
  case MT_VM2_LOAD_K:
    fprintf(out,
            "    r = vm2_load_k(vm, &aot_program, (MtVm2InstrAbx){.a=%uU, "
            ".bx=%uU});\n",
            a, bx);
    break;
  case MT_VM2_LOAD_I16:
    fprintf(out,
            "    r = vm2_load_i16(vm, (MtVm2InstrAbx){.a=%uU, .bx=%uU});\n", a,
            bx);
    break;
  case MT_VM2_MOV:
    fprintf(out, "    r = vm2_mov(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n", a,
            b);
    break;
  case MT_VM2_ADD:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_ADD, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_SUB:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_SUB, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_MUL:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_MUL, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_DIV:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_DIV, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_MOD:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_MOD, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_FMUL:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_FMUL, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_FDIV:
    fprintf(out,
            "    r = vm2_arithmetic(vm, MT_VM2_FDIV, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_NEG:
    fprintf(out, "    r = vm2_neg(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n", a,
            b);
    break;
  case MT_VM2_ITOF:
    fprintf(out, "    r = vm2_itof(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n", a,
            b);
    break;
  case MT_VM2_FTOI:
    fprintf(out, "    r = vm2_ftoi(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n", a,
            b);
    break;
  case MT_VM2_EQ:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_EQ, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_NE:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_NE, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_LT:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_LT, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_LE:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_LE, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_GT:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_GT, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_GE:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_GE, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_AND:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_AND, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_OR:
    fprintf(out,
            "    r = vm2_compare(vm, MT_VM2_OR, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_NOT:
    fprintf(out, "    r = vm2_not(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n", a,
            b);
    break;
  case MT_VM2_JMP:
    fprintf(out, "    r = vm2_jmp(vm, &aot_program, %uU);\n", bx);
    break;
  case MT_VM2_JZ:
    fprintf(
        out,
        "    r = vm2_jz(vm, &aot_program, (MtVm2InstrAbx){.a=%uU, .bx=%uU});\n",
        a, bx);
    break;
  case MT_VM2_JNZ:
    fprintf(out,
            "    r = vm2_jnz(vm, &aot_program, (MtVm2InstrAbx){.a=%uU, "
            ".bx=%uU});\n",
            a, bx);
    break;
  case MT_VM2_CALL:
    fprintf(out,
            "    r = vm2_call(vm, &aot_program, (MtVm2InstrAbx){.a=%uU, "
            ".bx=%uU});\n",
            a, bx);
    break;
  case MT_VM2_RET:
    fprintf(out, "    r = vm2_ret(vm, &aot_program, %uU);\n", a);
    break;
  case MT_VM2_ARR_NEW:
    fprintf(out, "    r = vm2_arr_new(vm, (MtVm2InstrAbx){.a=%uU, .bx=%uU});\n",
            a, bx);
    break;
  case MT_VM2_ARR_GET:
    fprintf(
        out,
        "    r = vm2_arr_get(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU, .c=%uU});\n",
        a, b, c);
    break;
  case MT_VM2_ARR_SET:
    fprintf(
        out,
        "    r = vm2_arr_set(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU, .c=%uU});\n",
        a, b, c);
    break;
  case MT_VM2_ARR_LEN:
    fprintf(out, "    r = vm2_arr_len(vm, (MtVm2InstrAbc){.a=%uU, .b=%uU});\n",
            a, b);
    break;
  case MT_VM2_HOST_CALL:
    fprintf(out,
            "    r = vm2_host_call(vm, env.ctx, (MtVm2InstrAbc){.a=%uU, "
            ".b=%uU, .c=%uU});\n",
            a, b, c);
    break;
  case MT_VM2_YIELD:
    fprintf(out, "    r = vm2_yield(vm, %uU);\n", a);
    break;
  case MT_VM2_WAIT_FRAMES:
    fprintf(out, "    r = vm2_wait_frames(vm, %uU);\n", a);
    break;
  case MT_VM2_WAIT_US:
    fprintf(out, "    r = vm2_wait_us(vm, %uU);\n", a);
    break;
  case MT_VM2_AWAIT_EVENT:
    fprintf(out,
            "    r = vm2_await_event(vm, &aot_program, (MtVm2InstrAbx){.a=%uU, "
            ".bx=%uU});\n",
            a, bx);
    break;
  case MT_VM2_OP_INVALID:
    break;
  }
}
int main(int argc, char **argv) {
  if (argc < 3 || argc > 5) {
    fprintf(stderr,
            "usage: %s <source.mt2> <symbol> [--rules] [--embed-source]\n",
            argc > 0 && argv[0] ? argv[0] : "mtscript");
    return 2;
  }
  const char *name = argv[2];
  const char *letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
  if (!name[0] || !strchr(letters, name[0]) || strlen(name) > 48U ||
      name[strspn(
          name,
          "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")]) {
    fputs("error: invalid symbol\n", stderr);
    return 2;
  }
  bool use_rules = false;
  bool embed = false;
  for (int i = 3; i < argc; ++i) {
    if (!use_rules && strcmp(argv[i], "--rules") == 0)
      use_rules = true;
    else if (!embed && strcmp(argv[i], "--embed-source") == 0)
      embed = true;
    else {
      fprintf(stderr, "error: unknown or repeated option '%s'\n", argv[i]);
      return 2;
    }
  }
  if (read_source(argv[1]) != 0)
    return 1;

  if (embed && strlen(g_source) > MT_SCRIPT_DOC_MAX_BYTES) {
    fputs("error: embedded source exceeds the runtime script limit\n", stderr);
    return 1;
  }
  MtVm2HostBinding hosts[MT_RULES_BRIDGE_HOST_COUNT];
  const MtVm2HostBinding *hosts_ptr = NULL;
  size_t host_count = 0U;
  if (use_rules) {
    host_count =
        mt_rules_bridge_host_specs(hosts, (size_t)MT_RULES_BRIDGE_HOST_COUNT);
    if (host_count > (size_t)MT_RULES_BRIDGE_HOST_COUNT) {
      fprintf(stderr, "error: invalid rules host binding count\n");
      return 1;
    }
    hosts_ptr = hosts;
  }

  MtVm2Program program = {0};
  MtScript2Error err = {0};
  const MtResult res =
      mt_script2_compile(g_source, hosts_ptr, host_count, &program, &err);
  if (res != MT_SUCCESS) {
    if (err.message[0] != '\0') {
      fprintf(stderr, "error: line %" PRIu32 ", column %" PRIu32 ": %s\n",
              err.line, err.column, err.message);
    } else {
      fprintf(stderr, "error: compile failed: %s\n", mt_result_name(res));
    }
    return 1;
  }

  for (size_t i = 0; i < program.length; ++i) {
    const MtVm2Op op = mt_vm2_decode_abc(program.code[i]).op;
    if (op == MT_VM2_OP_INVALID ||
        ((op == MT_VM2_JMP || op == MT_VM2_JZ || op == MT_VM2_JNZ ||
          op == MT_VM2_CALL) &&
         (program.code[i] >> 16U) >= program.length)) {
      fputs("error: unsupported instruction\n", stderr);
      return 1;
    }
  }
  puts(
      "/* Generated by mtscript. Rebuild with the matching Mathot runtime. */\n"
      "#include \"script2_aot.h\"");
  print_program(stdout, &program);
  puts("static MtResult execute(MtVm2State *vm, ExecEnv env) {\n"
       "  MtResult r;\n"
       "  vm->status = MT_VM2_STATUS_READY;\n"
       "  vm->fault = MT_VM2_FAULT_NONE;\n"
       "  goto dispatch;\n"
       "dispatch:\n"
       "    switch (vm->pc) {");
  for (size_t i = 0; i < program.length; ++i) {
    printf("    case %zuU: goto pc_%zu;\n", i, i);
  }
  puts("    default: goto done;\n  }");
  for (size_t i = 0; i < program.length; ++i) {
    fprintf(stdout, "pc_%zu: /* line %" PRIu32 " */\n", i,
            program.code_lines[i]);
    puts("    r = vm2_begin(vm, env.steps_in_slice);\n"
         "    if (r != MT_SUCCESS) return r;");
    emit_op(stdout, program.code[i]);
    puts("    if (r != MT_SUCCESS || vm->status != MT_VM2_STATUS_READY) return "
         "r;");
    const MtVm2Op op = mt_vm2_decode_abc(program.code[i]).op;
    const unsigned dest = program.code[i] >> 16U;
    if (op == MT_VM2_RET)
      puts("    goto dispatch;");
    if (op == MT_VM2_JMP || op == MT_VM2_CALL)
      printf("    goto pc_%u;\n", dest);
    if (op == MT_VM2_JZ || op == MT_VM2_JNZ)
      printf("    if (vm->pc == %uU) goto pc_%u;\n", dest, dest);
  }
  puts("done:\n"
       "  vm->result = 0;\n"
       "  vm->status = MT_VM2_STATUS_FINISHED;\n"
       "  return MT_SUCCESS;\n}");
  if (embed) {
    puts("static const unsigned char source_bytes[] = {");
    for (size_t i = 0; g_source[i]; ++i) {
      printf("%u,", (unsigned)(unsigned char)g_source[i]);
      if (i % 20U == 19U)
        putchar('\n');
    }
    puts("\n};");
  }
  printf("const MtScriptAot mt_aot_script_%s = {&aot_program, execute, %s};\n",
         name, embed ? "source_bytes, sizeof source_bytes" : "NULL, 0U");
  if (ferror(stdout) || fflush(stdout) != 0) {
    fprintf(stderr, "error: failed to write output\n");
    return 1;
  }
  return 0;
}
