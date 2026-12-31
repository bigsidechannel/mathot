#include <ctype.h>
#include <limits.h>
#include <mathot/script_vm.h>
#include <stdio.h>
#include <string.h>

enum : uint32_t {
  S2_MAX_DEPTH = 64U,
  S2_MAX_ENUMS = 16U,
  S2_MAX_ENUM_VALS = 16U,
  S2_MAX_STRUCTS = 16U,
  S2_MAX_FIELDS = 8U,
  S2_MAX_FUNCS = 16U,
  S2_MAX_PARAMS = 8U,
  S2_MAX_LOCALS = 64U
};

typedef enum {
  T2_EOF = 0,
  T2_INT,
  T2_FIXED,
  T2_STRING,
  T2_IDENT,
  T2_LET,
  T2_IF,
  T2_ELSE,
  T2_WHILE,
  T2_RETURN,
  T2_FN,
  T2_STRUCT,
  T2_ENUM,
  T2_ARRAY,
  T2_TRUE,
  T2_FALSE,
  T2_YIELD,
  T2_WAIT_FRAMES,
  T2_WAIT_SECONDS,
  T2_AWAIT_EVENT,
  T2_LEN,
  T2_TYPE_INT,
  T2_TYPE_BOOL,
  T2_TYPE_FIXED,
  T2_LPAREN,
  T2_RPAREN,
  T2_LBRACE,
  T2_RBRACE,
  T2_LBRACKET,
  T2_RBRACKET,
  T2_SEMI,
  T2_COMMA,
  T2_COLON,
  T2_DOT,
  T2_ARROW,
  T2_ASSIGN,
  T2_PLUS,
  T2_MINUS,
  T2_STAR,
  T2_SLASH,
  T2_PERCENT,
  T2_EQ,
  T2_NE,
  T2_LT,
  T2_LE,
  T2_GT,
  T2_GE,
  T2_AND,
  T2_OR,
  T2_BANG,
  T2_INVALID
} Tok2Kind;

typedef struct {
  Tok2Kind kind;
  int64_t num;
  char text[32];
  uint32_t line;
  uint32_t col;
} Tok2;

typedef struct {
  char name[32];
  int64_t value;
} EnumMember;

typedef struct {
  char name[32];
  EnumMember members[S2_MAX_ENUM_VALS];
  size_t member_count;
} EnumDef;

typedef struct {
  char name[32];
  MtVm2Type type;
} StructField;

typedef struct {
  char name[32];
  StructField fields[S2_MAX_FIELDS];
  size_t field_count;
} StructDef;

typedef struct {
  char name[32];
  MtVm2Type param_types[S2_MAX_PARAMS];
  size_t param_count;
  MtVm2Type return_type;
  uint16_t entry_pc;
} FuncDef;

typedef struct {
  char name[32];
  MtVm2Type type;
  uint8_t reg;
  uint8_t struct_id;
  MtVm2Type elem_type;
} LocalVar;

typedef struct {
  MtVm2Type type;
  uint8_t reg;
  uint8_t struct_id;
  MtVm2Type elem_type;
  bool is_temp;
  bool can_retarget;
  size_t emit_pc;
} ExprVal;

typedef struct {
  const char *src;
  size_t pos;
  uint32_t line;
  uint32_t col;
  Tok2 cur;

  MtVm2Program *prog;
  const MtVm2HostBinding *hosts;
  size_t host_count;
  MtScript2Error *err_out;

  EnumDef enums[S2_MAX_ENUMS];
  size_t enum_count;
  StructDef structs[S2_MAX_STRUCTS];
  size_t struct_count;
  FuncDef funcs[S2_MAX_FUNCS];
  size_t func_count;

  LocalVar locals[S2_MAX_LOCALS];
  size_t local_count;
  uint8_t reg_top;
  uint8_t saved_reg_top;
  bool in_func;
  uint8_t cur_func_idx;
  uint32_t emit_line;
  MtVm2Type cur_func_ret;
  uint32_t depth;
  bool has_error;
} Comp2;

static void copy_str32(char dst[32], const char *src) {
  size_t i = 0U;
  while (i < 31U && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static void fail_at(Comp2 *c, uint32_t line, const char *msg, uint32_t col) {
  if (c->has_error)
    return;
  c->has_error = true;
  if (c->err_out) {
    c->err_out->line = line;
    c->err_out->column = col;
    size_t i = 0U;
    while (i + 1U < sizeof(c->err_out->message) && msg[i] != '\0') {
      c->err_out->message[i] = msg[i];
      ++i;
    }
    c->err_out->message[i] = '\0';
  }
}

static void fail_cur(Comp2 *c, const char *msg) {
  fail_at(c, c->cur.line, msg, c->cur.col);
}

static char peek_ch(const Comp2 *c) { return c->src[c->pos]; }

static char advance_ch(Comp2 *c) {
  const char ch = c->src[c->pos++];
  if (ch == '\n') {
    ++c->line;
    c->col = 1U;
  } else {
    ++c->col;
  }
  return ch;
}

static void skip_ws2(Comp2 *c) {
  for (;;) {
    while (peek_ch(c) != '\0' && isspace((unsigned char)peek_ch(c)))
      (void)advance_ch(c);
    if (peek_ch(c) == '/' && c->src[c->pos + 1U] == '/') {
      while (peek_ch(c) != '\0' && peek_ch(c) != '\n')
        (void)advance_ch(c);
    } else {
      break;
    }
  }
}

static Tok2Kind classify_keyword(const char *s) {
  if (strcmp(s, "let") == 0)
    return T2_LET;
  if (strcmp(s, "if") == 0)
    return T2_IF;
  if (strcmp(s, "else") == 0)
    return T2_ELSE;
  if (strcmp(s, "while") == 0)
    return T2_WHILE;
  if (strcmp(s, "return") == 0)
    return T2_RETURN;
  if (strcmp(s, "fn") == 0)
    return T2_FN;
  if (strcmp(s, "struct") == 0)
    return T2_STRUCT;
  if (strcmp(s, "enum") == 0)
    return T2_ENUM;
  if (strcmp(s, "array") == 0)
    return T2_ARRAY;
  if (strcmp(s, "true") == 0)
    return T2_TRUE;
  if (strcmp(s, "false") == 0)
    return T2_FALSE;
  if (strcmp(s, "yield") == 0)
    return T2_YIELD;
  if (strcmp(s, "wait_frames") == 0)
    return T2_WAIT_FRAMES;
  if (strcmp(s, "wait_seconds") == 0)
    return T2_WAIT_SECONDS;
  if (strcmp(s, "await_event") == 0)
    return T2_AWAIT_EVENT;
  if (strcmp(s, "len") == 0)
    return T2_LEN;
  if (strcmp(s, "int") == 0)
    return T2_TYPE_INT;
  if (strcmp(s, "bool") == 0)
    return T2_TYPE_BOOL;
  if (strcmp(s, "fixed") == 0)
    return T2_TYPE_FIXED;
  return T2_IDENT;
}

static void lex_number(Comp2 *c, Tok2 *t) {
  int64_t whole = 0;
  while (isdigit((unsigned char)peek_ch(c))) {
    const int64_t d = (int64_t)(advance_ch(c) - '0');
    if (whole > (INT64_MAX - d) / 10) {
      fail_at(c, t->line, "integer literal overflow", t->col);
      t->kind = T2_INVALID;
      return;
    }
    whole = whole * 10 + d;
  }
  if (peek_ch(c) == '.' && isdigit((unsigned char)c->src[c->pos + 1U])) {
    (void)advance_ch(c);
    int64_t frac = 0;
    uint32_t digits = 0U;
    while (isdigit((unsigned char)peek_ch(c))) {
      if (digits >= 6U) {
        fail_at(c, t->line, "fixed literal exceeds 6 decimals", t->col);
        t->kind = T2_INVALID;
        return;
      }
      frac = frac * 10 + (int64_t)(advance_ch(c) - '0');
      ++digits;
    }
    while (digits < 6U) {
      frac *= 10;
      ++digits;
    }
    const int64_t scale = (int64_t)MT_VM2_FIXED_SCALE;
    if (whole > (INT64_MAX - frac) / scale) {
      fail_at(c, t->line, "fixed literal overflow", t->col);
      t->kind = T2_INVALID;
      return;
    }
    t->kind = T2_FIXED;
    t->num = whole * scale + frac;
    return;
  }
  t->kind = T2_INT;
  t->num = whole;
}

static void lex_string(Comp2 *c, Tok2 *t) {
  (void)advance_ch(c);
  size_t n = 0U;
  while (peek_ch(c) != '\0' && peek_ch(c) != '"') {
    const unsigned char ch = (unsigned char)advance_ch(c);
    if (ch < 32U || ch == 127U) {
      fail_at(c, t->line, "control character in string literal", t->col);
      t->kind = T2_INVALID;
      return;
    }
    if (n + 1U >= MT_VM2_STRING_LEN_MAX) {
      fail_at(c, t->line, "string literal exceeds 31 bytes", t->col);
      t->kind = T2_INVALID;
      return;
    }
    t->text[n++] = (char)ch;
  }
  if (peek_ch(c) != '"') {
    fail_at(c, t->line, "unterminated string literal", t->col);
    t->kind = T2_INVALID;
    return;
  }
  (void)advance_ch(c);
  if (n == 0U) {
    fail_at(c, t->line, "empty event string literal", t->col);
    t->kind = T2_INVALID;
    return;
  }
  t->text[n] = '\0';
  t->kind = T2_STRING;
}

static void next_tok2(Comp2 *c) {
  skip_ws2(c);
  Tok2 t = {.kind = T2_EOF, .line = c->line, .col = c->col};
  const char ch = peek_ch(c);
  if (ch == '\0') {
    c->cur = t;
    return;
  }
  if (isdigit((unsigned char)ch)) {
    lex_number(c, &t);
    c->cur = t;
    return;
  }
  if (ch == '"') {
    lex_string(c, &t);
    c->cur = t;
    return;
  }
  if (isalpha((unsigned char)ch) || ch == '_') {
    size_t n = 0U;
    while (isalnum((unsigned char)peek_ch(c)) || peek_ch(c) == '_') {
      if (n + 1U >= sizeof(t.text)) {
        fail_at(c, t.line, "identifier exceeds 31 chars", t.col);
        t.kind = T2_INVALID;
        c->cur = t;
        return;
      }
      t.text[n++] = advance_ch(c);
    }
    t.text[n] = '\0';
    t.kind = classify_keyword(t.text);
    c->cur = t;
    return;
  }

  const char next = c->src[c->pos + 1U];
  if (ch == '-' && next == '>') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_ARROW;
    c->cur = t;
    return;
  }
  if (ch == '=' && next == '=') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_EQ;
    c->cur = t;
    return;
  }
  if (ch == '!' && next == '=') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_NE;
    c->cur = t;
    return;
  }
  if (ch == '<' && next == '=') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_LE;
    c->cur = t;
    return;
  }
  if (ch == '>' && next == '=') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_GE;
    c->cur = t;
    return;
  }
  if (ch == '&' && next == '&') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_AND;
    c->cur = t;
    return;
  }
  if (ch == '|' && next == '|') {
    (void)advance_ch(c);
    (void)advance_ch(c);
    t.kind = T2_OR;
    c->cur = t;
    return;
  }

  (void)advance_ch(c);
  switch (ch) {
  case '(':
    t.kind = T2_LPAREN;
    break;
  case ')':
    t.kind = T2_RPAREN;
    break;
  case '{':
    t.kind = T2_LBRACE;
    break;
  case '}':
    t.kind = T2_RBRACE;
    break;
  case '[':
    t.kind = T2_LBRACKET;
    break;
  case ']':
    t.kind = T2_RBRACKET;
    break;
  case ';':
    t.kind = T2_SEMI;
    break;
  case ',':
    t.kind = T2_COMMA;
    break;
  case ':':
    t.kind = T2_COLON;
    break;
  case '.':
    t.kind = T2_DOT;
    break;
  case '=':
    t.kind = T2_ASSIGN;
    break;
  case '+':
    t.kind = T2_PLUS;
    break;
  case '-':
    t.kind = T2_MINUS;
    break;
  case '*':
    t.kind = T2_STAR;
    break;
  case '/':
    t.kind = T2_SLASH;
    break;
  case '%':
    t.kind = T2_PERCENT;
    break;
  case '<':
    t.kind = T2_LT;
    break;
  case '>':
    t.kind = T2_GT;
    break;
  case '!':
    t.kind = T2_BANG;
    break;
  default:
    t.kind = T2_INVALID;
    fail_at(c, t.line, "unexpected character", t.col);
    break;
  }
  c->cur = t;
}

static bool expect2(Comp2 *c, Tok2Kind kind, const char *msg) {
  if (c->has_error)
    return false;
  if (c->cur.kind != kind) {
    fail_cur(c, msg);
    return false;
  }
  next_tok2(c);
  return true;
}

static size_t emit_word(Comp2 *c, uint32_t word) {
  if (c->prog->length >= MT_VM2_CODE_MAX) {
    fail_cur(c, "bytecode exceeds MT_VM2_CODE_MAX");
    return 0U;
  }
  const size_t pc = c->prog->length++;
  c->prog->code[pc] = word;
  c->prog->code_lines[pc] = (c->emit_line > 0U) ? c->emit_line : c->cur.line;
  return pc;
}

static size_t emit_abc(Comp2 *c, MtVm2InstrAbc ins) {
  return emit_word(c, mt_vm2_encode_abc(ins));
}

static size_t emit_abx(Comp2 *c, MtVm2InstrAbx ins) {
  return emit_word(c, mt_vm2_encode_abx(ins));
}

static void patch_bx(Comp2 *c, size_t pc, uint16_t bx) {
  if (c->has_error || pc >= c->prog->length)
    return;
  c->prog->code[pc] = (c->prog->code[pc] & 0x0000FFFFU) | ((uint32_t)bx << 16U);
}

static void patch_reg_a(Comp2 *c, size_t pc, uint8_t reg) {
  if (c->has_error || pc >= c->prog->length)
    return;
  c->prog->code[pc] = (c->prog->code[pc] & 0xFFFF00FFU) | ((uint32_t)reg << 8U);
}

static uint16_t add_const(Comp2 *c, int64_t val) {
  for (size_t i = 0U; i < c->prog->const_count; ++i) {
    if (c->prog->consts[i] == val)
      return (uint16_t)i;
  }
  if (c->prog->const_count >= MT_VM2_CONSTS_MAX) {
    fail_cur(c, "constant pool full");
    return 0U;
  }
  const uint16_t idx = (uint16_t)c->prog->const_count++;
  c->prog->consts[idx] = val;
  return idx;
}

static uint16_t add_string(Comp2 *c, const char *s) {
  for (size_t i = 0U; i < c->prog->string_count; ++i) {
    if (strcmp(c->prog->strings[i], s) == 0)
      return (uint16_t)i;
  }
  if (c->prog->string_count >= MT_VM2_STRINGS_MAX) {
    fail_cur(c, "string pool full");
    return 0U;
  }
  const uint16_t idx = (uint16_t)c->prog->string_count++;
  copy_str32(c->prog->strings[idx], s);
  return idx;
}

static uint8_t alloc_regs(Comp2 *c, uint8_t count) {
  if (count == 0U || (size_t)c->reg_top + (size_t)count > MT_VM2_REGS_MAX) {
    fail_cur(c, "register file exhausted");
    return 0U;
  }
  const uint8_t base = c->reg_top;
  c->reg_top = (uint8_t)(c->reg_top + count);
  return base;
}

static uint8_t alloc_temp(Comp2 *c) { return alloc_regs(c, 1U); }

static void release_expr(Comp2 *c, ExprVal v) {
  if (v.is_temp && (uint8_t)(v.reg + 1U) == c->reg_top)
    --c->reg_top;
}

static size_t emit_load_imm(uint8_t reg, Comp2 *c, int64_t val) {
  if (val >= -32768 && val <= 32767) {
    const uint16_t raw = (val >= 0) ? (uint16_t)val : (uint16_t)(65536LL + val);
    return emit_abx(
        c, (MtVm2InstrAbx){.op = MT_VM2_LOAD_I16, .a = reg, .bx = raw});
  }
  const uint16_t ki = add_const(c, val);
  return emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_LOAD_K, .a = reg, .bx = ki});
}

static int find_enum(const Comp2 *c, const char *name) {
  for (size_t i = 0U; i < c->enum_count; ++i) {
    if (strcmp(c->enums[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static int find_struct(const Comp2 *c, const char *name) {
  for (size_t i = 0U; i < c->struct_count; ++i) {
    if (strcmp(c->structs[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static int find_field(const StructDef *sd, const char *name) {
  for (size_t i = 0U; i < sd->field_count; ++i) {
    if (strcmp(sd->fields[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static int find_func(const Comp2 *c, const char *name) {
  for (size_t i = 0U; i < c->func_count; ++i) {
    if (strcmp(c->funcs[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static int find_host2(const Comp2 *c, const char *name) {
  if (!c->hosts)
    return -1;
  for (size_t i = 0U; i < c->host_count; ++i) {
    if (c->hosts[i].name && strcmp(c->hosts[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static int find_local(const Comp2 *c, const char *name) {
  for (size_t i = c->local_count; i > 0U; --i) {
    if (strcmp(c->locals[i - 1U].name, name) == 0)
      return (int)(i - 1U);
  }
  return -1;
}

static bool is_scalar(MtVm2Type t) {
  return t == MT_VM2_TYPE_INT || t == MT_VM2_TYPE_BOOL ||
         t == MT_VM2_TYPE_FIXED;
}

static bool parse_scalar_type(Comp2 *c, MtVm2Type *out) {
  if (c->cur.kind == T2_TYPE_INT) {
    *out = MT_VM2_TYPE_INT;
    next_tok2(c);
    return true;
  }
  if (c->cur.kind == T2_TYPE_BOOL) {
    *out = MT_VM2_TYPE_BOOL;
    next_tok2(c);
    return true;
  }
  if (c->cur.kind == T2_TYPE_FIXED) {
    *out = MT_VM2_TYPE_FIXED;
    next_tok2(c);
    return true;
  }
  fail_cur(c, "expected scalar type (int, bool, fixed)");
  return false;
}

static void record_local_meta(Comp2 *c, const LocalVar *lv) {
  if (c->prog->local_count >= MT_VM2_LOCALS_MAX)
    return;
  MtVm2LocalInfo meta = {
      .type = lv->type,
      .reg = lv->reg,
      .func_index = c->in_func ? c->cur_func_idx : 0xFFU,
      .elem_type = (uint8_t)lv->elem_type,
  };
  copy_str32(meta.name, lv->name);
  c->prog->locals[c->prog->local_count++] = meta;
}

static void record_top_var(Comp2 *c, const LocalVar *lv) {
  record_local_meta(c, lv);
  if (c->in_func || c->prog->var_count >= MT_VM2_REGS_MAX)
    return;
  MtVm2VarInfo info = {
      .type = lv->type,
      .reg = lv->reg,
      .struct_id = lv->struct_id,
      .elem_type = (uint8_t)lv->elem_type,
  };
  copy_str32(info.name, lv->name);
  c->prog->vars[c->prog->var_count++] = info;
}

static ExprVal parse_expr2(Comp2 *c);
static void parse_stmt2(Comp2 *c);
static void parse_block2(Comp2 *c);

static ExprVal emit_into_temp(Comp2 *c, ExprVal src) {
  if (src.is_temp)
    return src;
  const uint8_t dst = alloc_temp(c);
  const size_t pc = emit_abc(
      c, (MtVm2InstrAbc){.op = MT_VM2_MOV, .a = dst, .b = src.reg, .c = 0U});
  return (ExprVal){
      .type = src.type,
      .reg = dst,
      .struct_id = src.struct_id,
      .elem_type = src.elem_type,
      .is_temp = true,
      .can_retarget = true,
      .emit_pc = pc,
  };
}

static ExprVal parse_struct_literal(Comp2 *c, uint8_t struct_id) {
  const StructDef *sd = &c->structs[struct_id];
  const uint8_t base = alloc_regs(c, (uint8_t)sd->field_count);
  bool seen[S2_MAX_FIELDS] = {false};
  expect2(c, T2_LBRACE, "expected '{' for struct literal");
  while (!c->has_error && c->cur.kind != T2_RBRACE && c->cur.kind != T2_EOF) {
    if (c->cur.kind != T2_IDENT) {
      fail_cur(c, "expected struct field name");
      return (ExprVal){0};
    }
    const int fi = find_field(sd, c->cur.text);
    if (fi < 0) {
      fail_cur(c, "unknown struct field");
      return (ExprVal){0};
    }
    if (seen[fi]) {
      fail_cur(c, "duplicate struct field initializer");
      return (ExprVal){0};
    }
    next_tok2(c);
    expect2(c, T2_COLON, "expected ':' after struct field");
    const uint8_t saved_top = c->reg_top;
    ExprVal fv = parse_expr2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (fv.type != sd->fields[fi].type) {
      fail_cur(c, "struct field initializer type mismatch");
      return (ExprVal){0};
    }
    const uint8_t dst = (uint8_t)(base + (uint8_t)fi);
    if (fv.can_retarget && fv.is_temp && fv.emit_pc + 1U == c->prog->length) {
      patch_reg_a(c, fv.emit_pc, dst);
    } else if (fv.reg != dst) {
      emit_abc(
          c, (MtVm2InstrAbc){.op = MT_VM2_MOV, .a = dst, .b = fv.reg, .c = 0U});
    }
    c->reg_top = saved_top;
    seen[fi] = true;
    if (c->cur.kind == T2_COMMA) {
      next_tok2(c);
      if (c->cur.kind == T2_RBRACE)
        break;
    } else if (c->cur.kind != T2_RBRACE) {
      fail_cur(c, "expected ',' or '}' in struct literal");
      return (ExprVal){0};
    }
  }
  expect2(c, T2_RBRACE, "expected '}' closing struct literal");
  for (size_t i = 0U; i < sd->field_count; ++i) {
    if (!seen[i]) {
      fail_cur(c, "missing struct field initializer");
      return (ExprVal){0};
    }
  }
  return (ExprVal){
      .type = MT_VM2_TYPE_STRUCT,
      .reg = base,
      .struct_id = struct_id,
      .is_temp = false,
      .can_retarget = false,
  };
}

static ExprVal parse_array_init(Comp2 *c) {
  expect2(c, T2_LT, "expected '<' after array");
  MtVm2Type elem = MT_VM2_TYPE_INT;
  if (!parse_scalar_type(c, &elem))
    return (ExprVal){0};
  expect2(c, T2_COMMA, "expected ',' in array<T, N>");
  if (c->cur.kind != T2_INT || c->cur.num <= 0 ||
      c->cur.num > (int64_t)MT_VM2_ARRAY_LEN_MAX) {
    fail_cur(c, "array length must be 1..64");
    return (ExprVal){0};
  }
  const uint16_t arr_len = (uint16_t)c->cur.num;
  next_tok2(c);
  expect2(c, T2_GT, "expected '>' closing array type");
  expect2(c, T2_LPAREN, "expected '(' for array initializer");
  const uint8_t saved_top = c->reg_top;
  const ExprVal init = parse_expr2(c);
  if (c->has_error)
    return (ExprVal){0};
  if (init.type != elem) {
    fail_cur(c, "array initializer type mismatch");
    return (ExprVal){0};
  }
  expect2(c, T2_RPAREN, "expected ')' after array initializer");
  const uint8_t handle_reg = saved_top;
  if (c->reg_top == saved_top || init.reg == handle_reg)
    (void)alloc_temp(c);
  /* Move init value out of handle_reg if needed, then emit ARR_NEW. */
  uint8_t init_reg = init.reg;
  if (init_reg == handle_reg) {
    init_reg = alloc_temp(c);
    emit_abc(c, (MtVm2InstrAbc){
                    .op = MT_VM2_MOV, .a = init_reg, .b = handle_reg, .c = 0U});
  }
  emit_abx(
      c, (MtVm2InstrAbx){.op = MT_VM2_ARR_NEW, .a = handle_reg, .bx = arr_len});
  /* Initialize elements deterministically with a compact register loop. */
  const uint8_t idx_reg = alloc_temp(c);
  const uint8_t lim_reg = alloc_temp(c);
  const uint8_t cond_reg = alloc_temp(c);
  emit_load_imm(idx_reg, c, 0);
  emit_load_imm(lim_reg, c, (int64_t)arr_len);
  const size_t loop_pc = c->prog->length;
  emit_abc(c, (MtVm2InstrAbc){
                  .op = MT_VM2_LT, .a = cond_reg, .b = idx_reg, .c = lim_reg});
  const size_t jz_pc =
      emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JZ, .a = cond_reg, .bx = 0U});
  emit_abc(c, (MtVm2InstrAbc){.op = MT_VM2_ARR_SET,
                              .a = handle_reg,
                              .b = idx_reg,
                              .c = init_reg});
  const uint8_t one_reg = alloc_temp(c);
  emit_load_imm(one_reg, c, 1);
  emit_abc(c, (MtVm2InstrAbc){
                  .op = MT_VM2_ADD, .a = idx_reg, .b = idx_reg, .c = one_reg});
  emit_abx(c,
           (MtVm2InstrAbx){.op = MT_VM2_JMP, .a = 0U, .bx = (uint16_t)loop_pc});
  patch_bx(c, jz_pc, (uint16_t)c->prog->length);
  c->reg_top = (uint8_t)(saved_top + 1U);
  return (ExprVal){
      .type = MT_VM2_TYPE_ARRAY,
      .reg = handle_reg,
      .elem_type = elem,
      .is_temp = true,
      .can_retarget = false,
  };
}

static ExprVal parse_await_expr(Comp2 *c) {
  expect2(c, T2_AWAIT_EVENT, "expected await_event");
  expect2(c, T2_LPAREN, "expected '(' after await_event");
  if (c->cur.kind != T2_STRING) {
    fail_cur(c, "await_event expects a string literal");
    return (ExprVal){0};
  }
  const uint16_t str_idx = add_string(c, c->cur.text);
  next_tok2(c);
  expect2(c, T2_RPAREN, "expected ')' after await_event string");
  const uint8_t dst = alloc_temp(c);
  const size_t pc = emit_abx(
      c, (MtVm2InstrAbx){.op = MT_VM2_AWAIT_EVENT, .a = dst, .bx = str_idx});
  return (ExprVal){
      .type = MT_VM2_TYPE_INT,
      .reg = dst,
      .is_temp = true,
      .can_retarget = true,
      .emit_pc = pc,
  };
}

static ExprVal parse_call_args_and_emit(Comp2 *c, bool is_host,
                                        int target_idx) {
  const uint8_t base = c->reg_top;
  size_t expected = 0U;
  MtVm2Type ret_type = MT_VM2_TYPE_INT;
  const MtVm2Type *ptypes = NULL;

  if (is_host) {
    expected = c->hosts[target_idx].arity;
    ret_type = c->hosts[target_idx].return_type;
    ptypes = c->hosts[target_idx].param_types;
  } else {
    expected = c->funcs[target_idx].param_count;
    ret_type = c->funcs[target_idx].return_type;
    ptypes = c->funcs[target_idx].param_types;
  }

  /* Reserve argument window starting at base so nested calls never clobber. */
  const uint8_t win_slots = (uint8_t)(expected > 0U ? expected : 1U);
  (void)alloc_regs(c, win_slots);
  expect2(c, T2_LPAREN, "expected '(' for call");
  size_t argc = 0U;
  if (c->cur.kind != T2_RPAREN) {
    for (;;) {
      if (argc >= expected) {
        fail_cur(c, "too many arguments in call");
        return (ExprVal){0};
      }
      const uint8_t arg_top = c->reg_top;
      const ExprVal av = parse_expr2(c);
      if (c->has_error)
        return (ExprVal){0};
      const MtVm2Type want = ptypes ? ptypes[argc] : MT_VM2_TYPE_INT;
      if (ptypes && av.type != want) {
        fail_cur(c, "call argument type mismatch");
        return (ExprVal){0};
      }
      if (!is_scalar(av.type)) {
        fail_cur(c, "only scalar arguments supported in calls");
        return (ExprVal){0};
      }
      const uint8_t dst = (uint8_t)(base + (uint8_t)argc);
      if (av.can_retarget && av.is_temp && av.emit_pc + 1U == c->prog->length) {
        patch_reg_a(c, av.emit_pc, dst);
      } else if (av.reg != dst) {
        emit_abc(c, (MtVm2InstrAbc){
                        .op = MT_VM2_MOV, .a = dst, .b = av.reg, .c = 0U});
      }
      c->reg_top = arg_top;
      ++argc;
      if (c->cur.kind != T2_COMMA)
        break;
      next_tok2(c);
    }
  }
  expect2(c, T2_RPAREN, "expected ')' closing call");
  if (argc != expected) {
    fail_cur(c, "wrong argument count in call");
    return (ExprVal){0};
  }
  c->reg_top = (uint8_t)(base + 1U);
  size_t pc = 0U;
  if (is_host) {
    pc = emit_abc(c, (MtVm2InstrAbc){.op = MT_VM2_HOST_CALL,
                                     .a = base,
                                     .b = (uint8_t)target_idx,
                                     .c = (uint8_t)argc});
  } else {
    pc = emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_CALL,
                                     .a = base,
                                     .bx = c->funcs[target_idx].entry_pc});
  }
  return (ExprVal){
      .type = ret_type,
      .reg = base,
      .is_temp = true,
      .can_retarget = false,
      .emit_pc = pc,
  };
}

static ExprVal parse_primary2(Comp2 *c) {
  if (c->has_error)
    return (ExprVal){0};
  if (c->depth >= S2_MAX_DEPTH) {
    fail_cur(c, "expression nesting exceeds limit");
    return (ExprVal){0};
  }
  if (c->cur.kind == T2_INT) {
    const int64_t val = c->cur.num;
    next_tok2(c);
    const uint8_t reg = alloc_temp(c);
    const size_t pc = emit_load_imm(reg, c, val);
    return (ExprVal){.type = MT_VM2_TYPE_INT,
                     .reg = reg,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_FIXED) {
    const int64_t val = c->cur.num;
    next_tok2(c);
    const uint8_t reg = alloc_temp(c);
    const size_t pc = emit_load_imm(reg, c, val);
    return (ExprVal){.type = MT_VM2_TYPE_FIXED,
                     .reg = reg,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_TRUE || c->cur.kind == T2_FALSE) {
    const int64_t val = (c->cur.kind == T2_TRUE) ? 1 : 0;
    next_tok2(c);
    const uint8_t reg = alloc_temp(c);
    const size_t pc = emit_load_imm(reg, c, val);
    return (ExprVal){.type = MT_VM2_TYPE_BOOL,
                     .reg = reg,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_LPAREN) {
    ++c->depth;
    next_tok2(c);
    const ExprVal inner = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')'");
    --c->depth;
    return inner;
  }
  if (c->cur.kind == T2_AWAIT_EVENT)
    return parse_await_expr(c);
  if (c->cur.kind == T2_TYPE_INT || c->cur.kind == T2_TYPE_FIXED) {
    const MtVm2Type target =
        (c->cur.kind == T2_TYPE_INT) ? MT_VM2_TYPE_INT : MT_VM2_TYPE_FIXED;
    next_tok2(c);
    expect2(c, T2_LPAREN, "expected '(' for type cast");
    ++c->depth;
    ExprVal inner = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' closing type cast");
    --c->depth;
    if (c->has_error)
      return (ExprVal){0};
    if (inner.type != MT_VM2_TYPE_INT && inner.type != MT_VM2_TYPE_FIXED) {
      fail_cur(c, "cast only supports int and fixed");
      return (ExprVal){0};
    }
    if (inner.type == target)
      return inner;
    const uint8_t dst = inner.is_temp ? inner.reg : alloc_temp(c);
    const MtVm2Op op =
        (target == MT_VM2_TYPE_FIXED) ? MT_VM2_ITOF : MT_VM2_FTOI;
    const size_t pc = emit_abc(
        c, (MtVm2InstrAbc){.op = op, .a = dst, .b = inner.reg, .c = 0U});
    return (ExprVal){.type = target,
                     .reg = dst,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_LEN) {
    next_tok2(c);
    expect2(c, T2_LPAREN, "expected '(' after len");
    const ExprVal arr = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' after len argument");
    if (c->has_error)
      return (ExprVal){0};
    if (arr.type != MT_VM2_TYPE_ARRAY) {
      fail_cur(c, "len() requires an array");
      return (ExprVal){0};
    }
    const uint8_t dst = alloc_temp(c);
    const size_t pc = emit_abc(
        c,
        (MtVm2InstrAbc){.op = MT_VM2_ARR_LEN, .a = dst, .b = arr.reg, .c = 0U});
    return (ExprVal){.type = MT_VM2_TYPE_INT,
                     .reg = dst,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_IDENT) {
    char name[32];
    copy_str32(name, c->cur.text);
    next_tok2(c);

    if (c->cur.kind == T2_LPAREN) {
      const int fi = find_func(c, name);
      if (fi >= 0)
        return parse_call_args_and_emit(c, false, fi);
      const int hi = find_host2(c, name);
      if (hi >= 0)
        return parse_call_args_and_emit(c, true, hi);
      fail_cur(c, "unknown function or host binding");
      return (ExprVal){0};
    }
    if (c->cur.kind == T2_LBRACE) {
      const int si = find_struct(c, name);
      if (si < 0) {
        fail_cur(c, "unknown struct type");
        return (ExprVal){0};
      }
      return parse_struct_literal(c, (uint8_t)si);
    }
    if (c->cur.kind == T2_DOT) {
      const int ei = find_enum(c, name);
      if (ei >= 0) {
        next_tok2(c);
        if (c->cur.kind != T2_IDENT) {
          fail_cur(c, "expected enum member identifier");
          return (ExprVal){0};
        }
        const EnumDef *ed = &c->enums[ei];
        for (size_t i = 0U; i < ed->member_count; ++i) {
          if (strcmp(ed->members[i].name, c->cur.text) == 0) {
            next_tok2(c);
            const uint8_t reg = alloc_temp(c);
            const size_t pc = emit_load_imm(reg, c, ed->members[i].value);
            return (ExprVal){.type = MT_VM2_TYPE_INT,
                             .reg = reg,
                             .is_temp = true,
                             .can_retarget = true,
                             .emit_pc = pc};
          }
        }
        fail_cur(c, "unknown enum member");
        return (ExprVal){0};
      }
      const int li = find_local(c, name);
      if (li < 0 || c->locals[li].type != MT_VM2_TYPE_STRUCT) {
        fail_cur(c, "dot access requires enum or struct variable");
        return (ExprVal){0};
      }
      next_tok2(c);
      if (c->cur.kind != T2_IDENT) {
        fail_cur(c, "expected struct field name");
        return (ExprVal){0};
      }
      const StructDef *sd = &c->structs[c->locals[li].struct_id];
      const int fi = find_field(sd, c->cur.text);
      if (fi < 0) {
        fail_cur(c, "unknown struct field");
        return (ExprVal){0};
      }
      next_tok2(c);
      return (ExprVal){
          .type = sd->fields[fi].type,
          .reg = (uint8_t)(c->locals[li].reg + (uint8_t)fi),
          .is_temp = false,
          .can_retarget = false,
      };
    }

    const int li = find_local(c, name);
    if (li < 0) {
      fail_cur(c, "undefined variable");
      return (ExprVal){0};
    }
    ExprVal lv = {
        .type = c->locals[li].type,
        .reg = c->locals[li].reg,
        .struct_id = c->locals[li].struct_id,
        .elem_type = c->locals[li].elem_type,
        .is_temp = false,
        .can_retarget = false,
    };
    if (c->cur.kind == T2_LBRACKET) {
      if (lv.type != MT_VM2_TYPE_ARRAY) {
        fail_cur(c, "indexing requires an array variable");
        return (ExprVal){0};
      }
      next_tok2(c);
      const uint8_t saved_top = c->reg_top;
      const ExprVal idx = parse_expr2(c);
      expect2(c, T2_RBRACKET, "expected ']' closing index");
      if (c->has_error)
        return (ExprVal){0};
      if (idx.type != MT_VM2_TYPE_INT) {
        fail_cur(c, "array index must be int");
        return (ExprVal){0};
      }
      c->reg_top = saved_top;
      const uint8_t dst = alloc_temp(c);
      const size_t pc = emit_abc(
          c, (MtVm2InstrAbc){
                 .op = MT_VM2_ARR_GET, .a = dst, .b = lv.reg, .c = idx.reg});
      return (ExprVal){
          .type = lv.elem_type,
          .reg = dst,
          .is_temp = true,
          .can_retarget = true,
          .emit_pc = pc,
      };
    }
    return lv;
  }
  fail_cur(c, "expected expression");
  return (ExprVal){0};
}

static ExprVal parse_unary2(Comp2 *c) {
  if (c->has_error)
    return (ExprVal){0};
  if (c->depth >= S2_MAX_DEPTH) {
    fail_cur(c, "expression nesting exceeds limit");
    return (ExprVal){0};
  }
  if (c->cur.kind == T2_MINUS) {
    ++c->depth;
    next_tok2(c);
    ExprVal v = parse_unary2(c);
    --c->depth;
    if (c->has_error)
      return (ExprVal){0};
    if (v.type != MT_VM2_TYPE_INT && v.type != MT_VM2_TYPE_FIXED) {
      fail_cur(c, "unary '-' requires int or fixed");
      return (ExprVal){0};
    }
    const uint8_t dst = v.is_temp ? v.reg : alloc_temp(c);
    const size_t pc = emit_abc(
        c, (MtVm2InstrAbc){.op = MT_VM2_NEG, .a = dst, .b = v.reg, .c = 0U});
    return (ExprVal){.type = v.type,
                     .reg = dst,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  if (c->cur.kind == T2_BANG) {
    ++c->depth;
    next_tok2(c);
    ExprVal v = parse_unary2(c);
    --c->depth;
    if (c->has_error)
      return (ExprVal){0};
    if (v.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "unary '!' requires bool");
      return (ExprVal){0};
    }
    const uint8_t dst = v.is_temp ? v.reg : alloc_temp(c);
    const size_t pc = emit_abc(
        c, (MtVm2InstrAbc){.op = MT_VM2_NOT, .a = dst, .b = v.reg, .c = 0U});
    return (ExprVal){.type = MT_VM2_TYPE_BOOL,
                     .reg = dst,
                     .is_temp = true,
                     .can_retarget = true,
                     .emit_pc = pc};
  }
  return parse_primary2(c);
}

static ExprVal emit_binary(Comp2 *c, MtVm2Op op, ExprVal lhs, ExprVal rhs,
                           MtVm2Type result_type) {
  uint8_t dst = 0U;
  if (lhs.is_temp) {
    release_expr(c, rhs);
    dst = lhs.reg;
  } else if (rhs.is_temp) {
    dst = rhs.reg;
  } else {
    dst = alloc_temp(c);
  }
  const size_t pc = emit_abc(
      c, (MtVm2InstrAbc){.op = op, .a = dst, .b = lhs.reg, .c = rhs.reg});
  return (ExprVal){.type = result_type,
                   .reg = dst,
                   .is_temp = true,
                   .can_retarget = true,
                   .emit_pc = pc};
}

static ExprVal parse_mul2(Comp2 *c) {
  ExprVal lhs = parse_unary2(c);
  while (!c->has_error && (c->cur.kind == T2_STAR || c->cur.kind == T2_SLASH ||
                           c->cur.kind == T2_PERCENT)) {
    const Tok2Kind tk = c->cur.kind;
    next_tok2(c);
    const ExprVal rhs = parse_unary2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (lhs.type != rhs.type) {
      fail_cur(c, "binary arithmetic operands must have identical type");
      return (ExprVal){0};
    }
    if (tk == T2_PERCENT) {
      if (lhs.type != MT_VM2_TYPE_INT) {
        fail_cur(c, "'%' requires int operands");
        return (ExprVal){0};
      }
      lhs = emit_binary(c, MT_VM2_MOD, lhs, rhs, MT_VM2_TYPE_INT);
    } else if (lhs.type == MT_VM2_TYPE_INT) {
      lhs = emit_binary(c, (tk == T2_STAR) ? MT_VM2_MUL : MT_VM2_DIV, lhs, rhs,
                        MT_VM2_TYPE_INT);
    } else if (lhs.type == MT_VM2_TYPE_FIXED) {
      lhs = emit_binary(c, (tk == T2_STAR) ? MT_VM2_FMUL : MT_VM2_FDIV, lhs,
                        rhs, MT_VM2_TYPE_FIXED);
    } else {
      fail_cur(c, "operator requires int or fixed");
      return (ExprVal){0};
    }
  }
  return lhs;
}

static ExprVal parse_add2(Comp2 *c) {
  ExprVal lhs = parse_mul2(c);
  while (!c->has_error && (c->cur.kind == T2_PLUS || c->cur.kind == T2_MINUS)) {
    const Tok2Kind tk = c->cur.kind;
    next_tok2(c);
    const ExprVal rhs = parse_mul2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (lhs.type != rhs.type ||
        (lhs.type != MT_VM2_TYPE_INT && lhs.type != MT_VM2_TYPE_FIXED)) {
      fail_cur(c, "'+'/'-' require matching int or fixed operands");
      return (ExprVal){0};
    }
    lhs = emit_binary(c, (tk == T2_PLUS) ? MT_VM2_ADD : MT_VM2_SUB, lhs, rhs,
                      lhs.type);
  }
  return lhs;
}

static ExprVal parse_rel2(Comp2 *c) {
  ExprVal lhs = parse_add2(c);
  while (!c->has_error && (c->cur.kind == T2_LT || c->cur.kind == T2_LE ||
                           c->cur.kind == T2_GT || c->cur.kind == T2_GE)) {
    const Tok2Kind tk = c->cur.kind;
    next_tok2(c);
    const ExprVal rhs = parse_add2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (lhs.type != rhs.type ||
        (lhs.type != MT_VM2_TYPE_INT && lhs.type != MT_VM2_TYPE_FIXED)) {
      fail_cur(c, "comparison requires matching int or fixed operands");
      return (ExprVal){0};
    }
    MtVm2Op op = MT_VM2_LT;
    if (tk == T2_LE)
      op = MT_VM2_LE;
    else if (tk == T2_GT)
      op = MT_VM2_GT;
    else if (tk == T2_GE)
      op = MT_VM2_GE;
    lhs = emit_binary(c, op, lhs, rhs, MT_VM2_TYPE_BOOL);
  }
  return lhs;
}

static ExprVal parse_eq2(Comp2 *c) {
  ExprVal lhs = parse_rel2(c);
  while (!c->has_error && (c->cur.kind == T2_EQ || c->cur.kind == T2_NE)) {
    const Tok2Kind tk = c->cur.kind;
    next_tok2(c);
    const ExprVal rhs = parse_rel2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (lhs.type != rhs.type || !is_scalar(lhs.type)) {
      fail_cur(c, "equality requires matching scalar operands");
      return (ExprVal){0};
    }
    lhs = emit_binary(c, (tk == T2_EQ) ? MT_VM2_EQ : MT_VM2_NE, lhs, rhs,
                      MT_VM2_TYPE_BOOL);
  }
  return lhs;
}

static ExprVal parse_and2(Comp2 *c) {
  ExprVal lhs = parse_eq2(c);
  while (!c->has_error && c->cur.kind == T2_AND) {
    if (lhs.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "'&&' requires bool operands");
      return (ExprVal){0};
    }
    lhs = emit_into_temp(c, lhs);
    next_tok2(c);
    const size_t jz_pc =
        emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JZ, .a = lhs.reg, .bx = 0U});
    const uint8_t saved_top = c->reg_top;
    const ExprVal rhs = parse_eq2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (rhs.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "'&&' requires bool operands");
      return (ExprVal){0};
    }
    if (rhs.reg != lhs.reg)
      emit_abc(c, (MtVm2InstrAbc){
                      .op = MT_VM2_MOV, .a = lhs.reg, .b = rhs.reg, .c = 0U});
    c->reg_top = saved_top;
    patch_bx(c, jz_pc, (uint16_t)c->prog->length);
    lhs.can_retarget = false;
  }
  return lhs;
}

static ExprVal parse_expr2(Comp2 *c) {
  ExprVal lhs = parse_and2(c);
  while (!c->has_error && c->cur.kind == T2_OR) {
    if (lhs.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "'||' requires bool operands");
      return (ExprVal){0};
    }
    lhs = emit_into_temp(c, lhs);
    next_tok2(c);
    const size_t jnz_pc =
        emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JNZ, .a = lhs.reg, .bx = 0U});
    const uint8_t saved_top = c->reg_top;
    const ExprVal rhs = parse_and2(c);
    if (c->has_error)
      return (ExprVal){0};
    if (rhs.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "'||' requires bool operands");
      return (ExprVal){0};
    }
    if (rhs.reg != lhs.reg)
      emit_abc(c, (MtVm2InstrAbc){
                      .op = MT_VM2_MOV, .a = lhs.reg, .b = rhs.reg, .c = 0U});
    c->reg_top = saved_top;
    patch_bx(c, jnz_pc, (uint16_t)c->prog->length);
    lhs.can_retarget = false;
  }
  return lhs;
}

static void parse_block2(Comp2 *c) {
  if (c->has_error)
    return;
  if (c->depth >= S2_MAX_DEPTH) {
    fail_cur(c, "block nesting exceeds limit");
    return;
  }
  if (!expect2(c, T2_LBRACE, "expected '{'"))
    return;
  ++c->depth;
  while (!c->has_error && c->cur.kind != T2_RBRACE && c->cur.kind != T2_EOF)
    parse_stmt2(c);
  --c->depth;
  expect2(c, T2_RBRACE, "expected '}'");
}

static void store_value_into_reg(Comp2 *c, uint8_t dst, ExprVal val) {
  if (val.can_retarget && val.is_temp && val.emit_pc + 1U == c->prog->length) {
    patch_reg_a(c, val.emit_pc, dst);
  } else if (val.reg != dst) {
    emit_abc(
        c, (MtVm2InstrAbc){.op = MT_VM2_MOV, .a = dst, .b = val.reg, .c = 0U});
  }
}

static void parse_let_stmt(Comp2 *c) {
  next_tok2(c);
  if (c->cur.kind != T2_IDENT) {
    fail_cur(c, "expected variable name after let");
    return;
  }
  char name[32];
  copy_str32(name, c->cur.text);
  next_tok2(c);
  if (find_local(c, name) >= 0) {
    fail_cur(c, "duplicate variable declaration");
    return;
  }
  if (c->local_count >= S2_MAX_LOCALS) {
    fail_cur(c, "too many local variables");
    return;
  }

  bool has_ann = false;
  MtVm2Type ann_type = MT_VM2_TYPE_INT;
  uint8_t ann_struct = 0U;
  if (c->cur.kind == T2_COLON) {
    has_ann = true;
    next_tok2(c);
    if (c->cur.kind == T2_IDENT) {
      const int si = find_struct(c, c->cur.text);
      if (si < 0) {
        fail_cur(c, "unknown type annotation");
        return;
      }
      ann_type = MT_VM2_TYPE_STRUCT;
      ann_struct = (uint8_t)si;
      next_tok2(c);
    } else if (!parse_scalar_type(c, &ann_type)) {
      return;
    }
  }
  if (!expect2(c, T2_ASSIGN, "expected '=' in let statement"))
    return;

  if (c->cur.kind == T2_ARRAY) {
    if (has_ann) {
      fail_cur(c, "type annotation not allowed on array<T, N> initializer");
      return;
    }
    next_tok2(c);
    const ExprVal arr = parse_array_init(c);
    expect2(c, T2_SEMI, "expected ';' after let array statement");
    if (c->has_error)
      return;
    LocalVar lv = {
        .type = MT_VM2_TYPE_ARRAY,
        .reg = arr.reg,
        .elem_type = arr.elem_type,
    };
    copy_str32(lv.name, name);
    c->locals[c->local_count++] = lv;
    record_top_var(c, &lv);
    return;
  }

  /* Peek for struct literal directly assigned to a new struct variable. */
  if (c->cur.kind == T2_IDENT) {
    const int si = find_struct(c, c->cur.text);
    if (si >= 0) {
      const uint8_t var_base = c->reg_top;
      next_tok2(c);
      if (c->cur.kind == T2_LBRACE) {
        if (has_ann &&
            (ann_type != MT_VM2_TYPE_STRUCT || ann_struct != (uint8_t)si)) {
          fail_cur(c, "struct literal type does not match annotation");
          return;
        }
        const ExprVal sv = parse_struct_literal(c, (uint8_t)si);
        expect2(c, T2_SEMI, "expected ';' after struct declaration");
        if (c->has_error)
          return;
        LocalVar lv = {
            .type = MT_VM2_TYPE_STRUCT,
            .reg = var_base,
            .struct_id = sv.struct_id,
        };
        copy_str32(lv.name, name);
        c->locals[c->local_count++] = lv;
        record_top_var(c, &lv);
        return;
      }
      fail_cur(c, "expected '{' after struct type name");
      return;
    }
  }

  const uint8_t var_reg = c->reg_top;
  const uint8_t saved_top = c->reg_top;
  const uint32_t rhs_line = c->cur.line;
  const uint32_t rhs_col = c->cur.col;
  const ExprVal rhs = parse_expr2(c);
  expect2(c, T2_SEMI, "expected ';' after let statement");
  if (c->has_error)
    return;
  if (rhs.type == MT_VM2_TYPE_ARRAY) {
    fail_at(c, rhs_line, "cannot alias array variable", rhs_col);
    return;
  }
  if (rhs.type == MT_VM2_TYPE_STRUCT) {
    if (has_ann &&
        (ann_type != MT_VM2_TYPE_STRUCT || ann_struct != rhs.struct_id)) {
      fail_at(c, rhs_line, "struct type mismatch in let", rhs_col);
      return;
    }
    const StructDef *sd = &c->structs[rhs.struct_id];
    const uint8_t dst_base = alloc_regs(c, (uint8_t)sd->field_count);
    for (size_t i = 0U; i < sd->field_count; ++i) {
      emit_abc(c, (MtVm2InstrAbc){
                      .op = MT_VM2_MOV,
                      .a = (uint8_t)(dst_base + (uint8_t)i),
                      .b = (uint8_t)(rhs.reg + (uint8_t)i),
                      .c = 0U,
                  });
    }
    LocalVar lv = {
        .type = MT_VM2_TYPE_STRUCT,
        .reg = dst_base,
        .struct_id = rhs.struct_id,
    };
    copy_str32(lv.name, name);
    c->locals[c->local_count++] = lv;
    record_top_var(c, &lv);
    return;
  }
  if (has_ann && rhs.type != ann_type) {
    fail_at(c, rhs_line, "let initializer type does not match annotation",
            rhs_col);
    return;
  }
  store_value_into_reg(c, var_reg, rhs);
  c->reg_top = (uint8_t)(saved_top + 1U);
  LocalVar lv = {.type = rhs.type, .reg = var_reg};
  copy_str32(lv.name, name);
  c->locals[c->local_count++] = lv;
  record_top_var(c, &lv);
}

static void parse_stmt2(Comp2 *c) {
  if (c->has_error)
    return;
  c->emit_line = c->cur.line;
  if (c->cur.kind == T2_LET) {
    parse_let_stmt(c);
    return;
  }
  if (c->cur.kind == T2_IF) {
    next_tok2(c);
    expect2(c, T2_LPAREN, "expected '(' after if");
    const uint8_t saved_top = c->reg_top;
    const ExprVal cond = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' after if condition");
    if (c->has_error)
      return;
    const size_t jz_pc =
        emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JZ, .a = cond.reg, .bx = 0U});
    if (cond.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "if condition must be bool");
      return;
    }
    c->reg_top = saved_top;
    parse_block2(c);
    if (c->cur.kind == T2_ELSE) {
      next_tok2(c);
      const size_t jmp_pc =
          emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JMP, .a = 0U, .bx = 0U});
      c->prog->code_lines[jmp_pc] = 0U;
      patch_bx(c, jz_pc, (uint16_t)c->prog->length);
      parse_block2(c);
      patch_bx(c, jmp_pc, (uint16_t)c->prog->length);
    } else {
      patch_bx(c, jz_pc, (uint16_t)c->prog->length);
    }
    return;
  }
  if (c->cur.kind == T2_WHILE) {
    const uint32_t loop_line = c->cur.line;
    next_tok2(c);
    const size_t loop_pc = c->prog->length;
    expect2(c, T2_LPAREN, "expected '(' after while");
    const uint8_t saved_top = c->reg_top;
    const ExprVal cond = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' after while condition");
    if (c->has_error)
      return;
    if (cond.type != MT_VM2_TYPE_BOOL) {
      fail_cur(c, "while condition must be bool");
      return;
    }
    const size_t jz_pc =
        emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JZ, .a = cond.reg, .bx = 0U});
    c->reg_top = saved_top;
    parse_block2(c);
    c->emit_line = loop_line;
    emit_abx(
        c, (MtVm2InstrAbx){.op = MT_VM2_JMP, .a = 0U, .bx = (uint16_t)loop_pc});
    patch_bx(c, jz_pc, (uint16_t)c->prog->length);
    return;
  }
  if (c->cur.kind == T2_RETURN) {
    next_tok2(c);
    const uint8_t saved_top = c->reg_top;
    const ExprVal rv = parse_expr2(c);
    expect2(c, T2_SEMI, "expected ';' after return");
    if (c->has_error)
      return;
    if (!is_scalar(rv.type)) {
      fail_cur(c, "return requires scalar value");
      return;
    }
    if (c->in_func) {
      if (rv.type != c->cur_func_ret) {
        fail_cur(c, "return value type does not match function signature");
        return;
      }
      emit_abc(
          c, (MtVm2InstrAbc){.op = MT_VM2_RET, .a = rv.reg, .b = 0U, .c = 0U});
    } else {
      emit_abc(
          c, (MtVm2InstrAbc){.op = MT_VM2_HALT, .a = rv.reg, .b = 0U, .c = 0U});
    }
    c->reg_top = saved_top;
    return;
  }
  if (c->cur.kind == T2_YIELD) {
    next_tok2(c);
    const uint8_t saved_top = c->reg_top;
    if (c->cur.kind == T2_SEMI) {
      next_tok2(c);
      const uint8_t z = alloc_temp(c);
      emit_load_imm(z, c, 0);
      emit_abc(c,
               (MtVm2InstrAbc){.op = MT_VM2_YIELD, .a = z, .b = 0U, .c = 0U});
      c->reg_top = saved_top;
      return;
    }
    const ExprVal yv = parse_expr2(c);
    expect2(c, T2_SEMI, "expected ';' after yield");
    if (c->has_error)
      return;
    if (!is_scalar(yv.type)) {
      fail_cur(c, "yield requires scalar value");
      return;
    }
    emit_abc(
        c, (MtVm2InstrAbc){.op = MT_VM2_YIELD, .a = yv.reg, .b = 0U, .c = 0U});
    c->reg_top = saved_top;
    return;
  }
  if (c->cur.kind == T2_WAIT_FRAMES) {
    next_tok2(c);
    expect2(c, T2_LPAREN, "expected '(' after wait_frames");
    const uint8_t saved_top = c->reg_top;
    const ExprVal fv = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' after wait_frames argument");
    expect2(c, T2_SEMI, "expected ';' after wait_frames");
    if (c->has_error)
      return;
    if (fv.type != MT_VM2_TYPE_INT) {
      fail_cur(c, "wait_frames requires int argument");
      return;
    }
    emit_abc(c, (MtVm2InstrAbc){
                    .op = MT_VM2_WAIT_FRAMES, .a = fv.reg, .b = 0U, .c = 0U});
    c->reg_top = saved_top;
    return;
  }
  if (c->cur.kind == T2_WAIT_SECONDS) {
    next_tok2(c);
    expect2(c, T2_LPAREN, "expected '(' after wait_seconds");
    const uint8_t saved_top = c->reg_top;
    const ExprVal sv = parse_expr2(c);
    expect2(c, T2_RPAREN, "expected ')' after wait_seconds argument");
    expect2(c, T2_SEMI, "expected ';' after wait_seconds");
    if (c->has_error)
      return;
    uint8_t us_reg = sv.reg;
    if (sv.type == MT_VM2_TYPE_INT) {
      us_reg = sv.is_temp ? sv.reg : alloc_temp(c);
      emit_abc(c, (MtVm2InstrAbc){
                      .op = MT_VM2_ITOF, .a = us_reg, .b = sv.reg, .c = 0U});
    } else if (sv.type != MT_VM2_TYPE_FIXED) {
      fail_cur(c, "wait_seconds requires int or fixed argument");
      return;
    }
    emit_abc(c, (MtVm2InstrAbc){
                    .op = MT_VM2_WAIT_US, .a = us_reg, .b = 0U, .c = 0U});
    c->reg_top = saved_top;
    return;
  }
  if (c->cur.kind == T2_AWAIT_EVENT) {
    const uint8_t saved_top = c->reg_top;
    (void)parse_await_expr(c);
    expect2(c, T2_SEMI, "expected ';' after await_event");
    c->reg_top = saved_top;
    return;
  }
  if (c->cur.kind == T2_IDENT) {
    char name[32];
    copy_str32(name, c->cur.text);
    const Tok2 saved_tok = c->cur;
    const size_t saved_pos = c->pos;
    const uint32_t saved_line = c->line;
    const uint32_t saved_col = c->col;
    next_tok2(c);

    if (c->cur.kind == T2_ASSIGN) {
      const int li = find_local(c, name);
      if (li < 0) {
        fail_cur(c, "assignment to undefined variable");
        return;
      }
      next_tok2(c);
      const uint8_t saved_top = c->reg_top;
      const ExprVal rhs = parse_expr2(c);
      expect2(c, T2_SEMI, "expected ';' after assignment");
      if (c->has_error)
        return;
      const LocalVar *lv = &c->locals[li];
      if (lv->type == MT_VM2_TYPE_ARRAY) {
        fail_cur(c, "cannot reassign array handle");
        return;
      }
      if (lv->type == MT_VM2_TYPE_STRUCT) {
        if (rhs.type != MT_VM2_TYPE_STRUCT || rhs.struct_id != lv->struct_id) {
          fail_cur(c, "struct assignment type mismatch");
          return;
        }
        const StructDef *sd = &c->structs[lv->struct_id];
        for (size_t i = 0U; i < sd->field_count; ++i) {
          emit_abc(c, (MtVm2InstrAbc){
                          .op = MT_VM2_MOV,
                          .a = (uint8_t)(lv->reg + (uint8_t)i),
                          .b = (uint8_t)(rhs.reg + (uint8_t)i),
                          .c = 0U,
                      });
        }
        c->reg_top = saved_top;
        return;
      }
      if (rhs.type != lv->type) {
        fail_cur(c, "assignment type mismatch");
        return;
      }
      store_value_into_reg(c, lv->reg, rhs);
      c->reg_top = saved_top;
      return;
    }

    if (c->cur.kind == T2_DOT) {
      const int li = find_local(c, name);
      if (li < 0 || c->locals[li].type != MT_VM2_TYPE_STRUCT) {
        fail_cur(c, "field assignment requires struct variable");
        return;
      }
      next_tok2(c);
      if (c->cur.kind != T2_IDENT) {
        fail_cur(c, "expected struct field name");
        return;
      }
      const StructDef *sd = &c->structs[c->locals[li].struct_id];
      const int fi = find_field(sd, c->cur.text);
      if (fi < 0) {
        fail_cur(c, "unknown struct field");
        return;
      }
      next_tok2(c);
      expect2(c, T2_ASSIGN, "expected '=' in field assignment");
      const uint8_t saved_top = c->reg_top;
      const ExprVal rhs = parse_expr2(c);
      expect2(c, T2_SEMI, "expected ';' after field assignment");
      if (c->has_error)
        return;
      if (rhs.type != sd->fields[fi].type) {
        fail_cur(c, "struct field assignment type mismatch");
        return;
      }
      store_value_into_reg(c, (uint8_t)(c->locals[li].reg + (uint8_t)fi), rhs);
      c->reg_top = saved_top;
      return;
    }

    if (c->cur.kind == T2_LBRACKET) {
      const int li = find_local(c, name);
      if (li < 0 || c->locals[li].type != MT_VM2_TYPE_ARRAY) {
        fail_cur(c, "indexed assignment requires array variable");
        return;
      }
      next_tok2(c);
      const uint8_t saved_top = c->reg_top;
      const ExprVal idx = parse_expr2(c);
      expect2(c, T2_RBRACKET, "expected ']' closing index");
      if (c->has_error)
        return;
      if (idx.type != MT_VM2_TYPE_INT) {
        fail_cur(c, "array index must be int");
        return;
      }
      const uint8_t idx_reg = idx.reg;
      expect2(c, T2_ASSIGN, "expected '=' after array index");
      const ExprVal rhs = parse_expr2(c);
      expect2(c, T2_SEMI, "expected ';' after array assignment");
      if (c->has_error)
        return;
      if (rhs.type != c->locals[li].elem_type) {
        fail_cur(c, "array element assignment type mismatch");
        return;
      }
      emit_abc(c, (MtVm2InstrAbc){.op = MT_VM2_ARR_SET,
                                  .a = c->locals[li].reg,
                                  .b = idx_reg,
                                  .c = rhs.reg});
      c->reg_top = saved_top;
      return;
    }

    /* Rewind and parse expression statement (e.g. host or fn call). */
    c->cur = saved_tok;
    c->pos = saved_pos;
    c->line = saved_line;
    c->col = saved_col;
    const uint8_t saved_top = c->reg_top;
    (void)parse_expr2(c);
    expect2(c, T2_SEMI, "expected ';' after expression statement");
    c->reg_top = saved_top;
    return;
  }
  fail_cur(c, "expected statement");
}

static void parse_enum_decl(Comp2 *c) {
  next_tok2(c);
  if (c->enum_count >= S2_MAX_ENUMS) {
    fail_cur(c, "too many enum declarations");
    return;
  }
  if (c->cur.kind != T2_IDENT) {
    fail_cur(c, "expected enum name");
    return;
  }
  if (find_enum(c, c->cur.text) >= 0 || find_struct(c, c->cur.text) >= 0) {
    fail_cur(c, "duplicate type name");
    return;
  }
  EnumDef *ed = &c->enums[c->enum_count++];
  copy_str32(ed->name, c->cur.text);
  ed->member_count = 0U;
  next_tok2(c);
  expect2(c, T2_LBRACE, "expected '{' after enum name");
  int64_t next_val = 0;
  while (!c->has_error && c->cur.kind != T2_RBRACE && c->cur.kind != T2_EOF) {
    if (ed->member_count >= S2_MAX_ENUM_VALS) {
      fail_cur(c, "too many enum members");
      return;
    }
    if (c->cur.kind != T2_IDENT) {
      fail_cur(c, "expected enum member name");
      return;
    }
    EnumMember *m = &ed->members[ed->member_count++];
    copy_str32(m->name, c->cur.text);
    next_tok2(c);
    if (c->cur.kind == T2_ASSIGN) {
      next_tok2(c);
      bool neg = false;
      if (c->cur.kind == T2_MINUS) {
        neg = true;
        next_tok2(c);
      }
      if (c->cur.kind != T2_INT) {
        fail_cur(c, "enum value must be an integer literal");
        return;
      }
      next_val = neg ? -c->cur.num : c->cur.num;
      next_tok2(c);
    }
    m->value = next_val;
    if (next_val == INT64_MAX)
      next_val = INT64_MAX;
    else
      ++next_val;
    if (c->cur.kind == T2_COMMA) {
      next_tok2(c);
      if (c->cur.kind == T2_RBRACE)
        break;
    } else if (c->cur.kind != T2_RBRACE) {
      fail_cur(c, "expected ',' or '}' in enum");
      return;
    }
  }
  expect2(c, T2_RBRACE, "expected '}' closing enum");
  if (c->cur.kind == T2_SEMI)
    next_tok2(c);
}

static void parse_struct_decl(Comp2 *c) {
  next_tok2(c);
  if (c->struct_count >= S2_MAX_STRUCTS) {
    fail_cur(c, "too many struct declarations");
    return;
  }
  if (c->cur.kind != T2_IDENT) {
    fail_cur(c, "expected struct name");
    return;
  }
  if (find_struct(c, c->cur.text) >= 0 || find_enum(c, c->cur.text) >= 0) {
    fail_cur(c, "duplicate type name");
    return;
  }
  StructDef *sd = &c->structs[c->struct_count++];
  copy_str32(sd->name, c->cur.text);
  sd->field_count = 0U;
  next_tok2(c);
  expect2(c, T2_LBRACE, "expected '{' after struct name");
  while (!c->has_error && c->cur.kind != T2_RBRACE && c->cur.kind != T2_EOF) {
    if (sd->field_count >= S2_MAX_FIELDS) {
      fail_cur(c, "struct exceeds 8 fields");
      return;
    }
    if (c->cur.kind != T2_IDENT) {
      fail_cur(c, "expected struct field name");
      return;
    }
    if (find_field(sd, c->cur.text) >= 0) {
      fail_cur(c, "duplicate struct field name");
      return;
    }
    StructField *sf = &sd->fields[sd->field_count++];
    copy_str32(sf->name, c->cur.text);
    next_tok2(c);
    expect2(c, T2_COLON, "expected ':' after field name");
    if (!parse_scalar_type(c, &sf->type))
      return;
    if (c->cur.kind == T2_SEMI || c->cur.kind == T2_COMMA) {
      next_tok2(c);
    } else if (c->cur.kind != T2_RBRACE) {
      fail_cur(c, "expected ';', ',' or '}' in struct");
      return;
    }
  }
  expect2(c, T2_RBRACE, "expected '}' closing struct");
  if (sd->field_count == 0U) {
    fail_cur(c, "struct must declare at least one field");
    return;
  }
  if (c->cur.kind == T2_SEMI)
    next_tok2(c);
}

static void parse_fn_decl(Comp2 *c) {
  if (c->in_func) {
    fail_cur(c, "nested function declarations are not supported");
    return;
  }
  next_tok2(c);
  if (c->func_count >= S2_MAX_FUNCS) {
    fail_cur(c, "too many function declarations");
    return;
  }
  if (c->cur.kind != T2_IDENT) {
    fail_cur(c, "expected function name");
    return;
  }
  if (find_func(c, c->cur.text) >= 0 || find_host2(c, c->cur.text) >= 0) {
    fail_cur(c, "duplicate function name");
    return;
  }
  const uint32_t decl_line = c->cur.line;
  const size_t jmp_over =
      emit_abx(c, (MtVm2InstrAbx){.op = MT_VM2_JMP, .a = 0U, .bx = 0U});
  c->prog->code_lines[jmp_over] = 0U;
  const size_t fn_idx = c->func_count++;
  FuncDef *fd = &c->funcs[fn_idx];
  copy_str32(fd->name, c->cur.text);
  fd->param_count = 0U;
  fd->entry_pc = (uint16_t)c->prog->length;
  next_tok2(c);

  const size_t saved_locals = c->local_count;
  c->saved_reg_top = c->reg_top;
  c->reg_top = 0U;
  c->in_func = true;
  c->cur_func_idx = (uint8_t)fn_idx;

  expect2(c, T2_LPAREN, "expected '(' after function name");
  if (c->cur.kind != T2_RPAREN) {
    for (;;) {
      if (fd->param_count >= S2_MAX_PARAMS) {
        fail_cur(c, "function exceeds 8 parameters");
        return;
      }
      if (c->cur.kind != T2_IDENT) {
        fail_cur(c, "expected parameter name");
        return;
      }
      LocalVar pv = {.reg = alloc_temp(c)};
      copy_str32(pv.name, c->cur.text);
      next_tok2(c);
      expect2(c, T2_COLON, "expected ':' after parameter name");
      if (!parse_scalar_type(c, &pv.type))
        return;
      fd->param_types[fd->param_count++] = pv.type;
      c->locals[c->local_count++] = pv;
      record_local_meta(c, &pv);
      if (c->cur.kind != T2_COMMA)
        break;
      next_tok2(c);
    }
  }
  expect2(c, T2_RPAREN, "expected ')' after parameter list");
  expect2(c, T2_ARROW, "expected '->' and return type");
  if (!parse_scalar_type(c, &fd->return_type))
    return;
  c->cur_func_ret = fd->return_type;
  parse_block2(c);
  c->emit_line = (c->cur.line > 0U) ? c->cur.line : c->line;
  const uint8_t z = alloc_temp(c);
  emit_load_imm(z, c, 0);
  emit_abc(c, (MtVm2InstrAbc){.op = MT_VM2_RET, .a = z, .b = 0U, .c = 0U});
  if (fn_idx < MT_VM2_FUNCS_MAX) {
    MtVm2FuncInfo fi = {
        .entry_pc = fd->entry_pc,
        .end_pc = (uint16_t)c->prog->length,
        .decl_line = decl_line,
        .param_count = (uint8_t)fd->param_count,
    };
    copy_str32(fi.name, fd->name);
    for (size_t k = 0U; k < fd->param_count && k < 8U; ++k)
      fi.param_types[k] = fd->param_types[k];
    fi.return_type = fd->return_type;
    c->prog->funcs[fn_idx] = fi;
    c->prog->func_count = c->func_count;
  }
  patch_bx(c, jmp_over, (uint16_t)c->prog->length);

  c->in_func = false;
  c->cur_func_idx = 0xFFU;
  c->local_count = saved_locals;
  c->reg_top = c->saved_reg_top;
}

static void copy_err_msg(char dst[96], const char *src) {
  size_t i = 0U;
  while (i + 1U < 96U && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

MtResult mt_script2_compile(const char *source, const MtVm2HostBinding *hosts,
                            size_t host_count, MtVm2Program *out,
                            MtScript2Error *out_err) {
  if (out_err)
    *out_err = (MtScript2Error){0};
  if (!source || !out || host_count > MT_VM2_HOSTS_MAX ||
      (host_count > 0U && !hosts)) {
    if (out_err) {
      out_err->line = 1U;
      out_err->column = 1U;
      copy_err_msg(out_err->message, "invalid compile arguments");
    }
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < host_count; ++i) {
    if (!hosts[i].name || hosts[i].name[0] == '\0' ||
        hosts[i].arity > MT_VM2_HOST_ARITY_MAX) {
      if (out_err) {
        out_err->line = 1U;
        out_err->column = 1U;
        copy_err_msg(out_err->message, "invalid host binding metadata");
      }
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  *out = (MtVm2Program){0};
  Comp2 c = {
      .src = source,
      .pos = 0U,
      .line = 1U,
      .col = 1U,
      .prog = out,
      .hosts = hosts,
      .host_count = host_count,
      .err_out = out_err,
      .cur_func_idx = 0xFFU,
  };
  next_tok2(&c);
  while (!c.has_error && c.cur.kind != T2_EOF) {
    if (c.cur.kind == T2_ENUM)
      parse_enum_decl(&c);
    else if (c.cur.kind == T2_STRUCT)
      parse_struct_decl(&c);
    else if (c.cur.kind == T2_FN)
      parse_fn_decl(&c);
    else
      parse_stmt2(&c);
  }
  if (c.has_error || out->length == 0U) {
    if (!c.has_error)
      fail_cur(&c, "empty script program");
    *out = (MtVm2Program){0};
    return MT_ERROR_INVALID_ARGUMENT;
  }
  c.emit_line = 0U;
  if (c.reg_top < MT_VM2_REGS_MAX) {
    const uint8_t z = alloc_temp(&c);
    const size_t p1 = emit_load_imm(z, &c, 0);
    const size_t p2 = emit_abc(
        &c, (MtVm2InstrAbc){.op = MT_VM2_HALT, .a = z, .b = 0U, .c = 0U});
    out->code_lines[p1] = 0U;
    out->code_lines[p2] = 0U;
  } else {
    const size_t p1 = emit_abc(
        &c, (MtVm2InstrAbc){.op = MT_VM2_HALT, .a = 0U, .b = 0U, .c = 0U});
    out->code_lines[p1] = 0U;
  }
  if (c.has_error || mt_vm2_program_finalize(out) != MT_SUCCESS) {
    *out = (MtVm2Program){0};
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

int mt_script2_find_var(const MtVm2Program *program, const char *name) {
  if (!program || !name)
    return -1;
  for (size_t i = 0U; i < program->var_count; ++i) {
    if (strcmp(program->vars[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

MtResult mt_script2_eval(const char *source, const MtVm2Context *ctx,
                         MtVm2Sandbox sandbox, MtVm2State *out_state,
                         MtScript2Error *out_err) {
  if (out_err)
    *out_err = (MtScript2Error){0};
  if (!source || !out_state)
    return MT_ERROR_INVALID_ARGUMENT;
  MtVm2Program prog = {0};
  const MtResult cr =
      mt_script2_compile(source, ctx ? ctx->hosts : NULL,
                         ctx ? ctx->host_count : 0U, &prog, out_err);
  if (cr != MT_SUCCESS)
    return cr;
  const MtResult ir = mt_vm2_init(out_state, &prog, sandbox);
  if (ir != MT_SUCCESS)
    return ir;
  return mt_vm2_resume(out_state, &prog, ctx);
}
