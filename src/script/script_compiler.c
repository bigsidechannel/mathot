#include <ctype.h>
#include <limits.h>
#include <mathot/script_vm.h>
#include <stdlib.h>
#include <string.h>

enum { MT_SCRIPT_MAX_DEPTH = 64 };

typedef enum {
  TOK_EOF = 0,
  TOK_NUM,
  TOK_IDENT,
  TOK_LET,
  TOK_IF,
  TOK_ELSE,
  TOK_WHILE,
  TOK_RETURN,
  TOK_LPAREN,
  TOK_RPAREN,
  TOK_LBRACE,
  TOK_RBRACE,
  TOK_SEMI,
  TOK_COMMA,
  TOK_ASSIGN,
  TOK_PLUS,
  TOK_MINUS,
  TOK_STAR,
  TOK_SLASH,
  TOK_PERCENT,
  TOK_EQ,
  TOK_NE,
  TOK_LT,
  TOK_LE,
  TOK_GT,
  TOK_GE,
  TOK_AND,
  TOK_OR,
  TOK_BANG,
  TOK_INVALID,
} TokKind;

typedef struct {
  TokKind kind;
  int64_t num;
  char text[32];
} Token;

typedef struct {
  const char *src;
  size_t pos;
  Token cur;
  MtScriptBytecode *bc;
  const MtVmHostBinding *hosts;
  size_t host_count;
  size_t depth;
  bool error;
} Parser;

static void skip_ws(Parser *p) {
  for (;;) {
    while (p->src[p->pos] && isspace((unsigned char)p->src[p->pos]))
      ++p->pos;
    if (p->src[p->pos] == '/' && p->src[p->pos + 1] == '/') {
      while (p->src[p->pos] && p->src[p->pos] != '\n')
        ++p->pos;
    } else {
      break;
    }
  }
}

static void next_tok(Parser *p) {
  skip_ws(p);
  const char c = p->src[p->pos];
  if (c == '\0') {
    p->cur = (Token){.kind = TOK_EOF};
    return;
  }
  if (isdigit((unsigned char)c)) {
    int64_t val = 0;
    while (isdigit((unsigned char)p->src[p->pos])) {
      const int64_t digit = (int64_t)(p->src[p->pos++] - '0');
      if (val > (INT64_MAX - digit) / 10) {
        p->error = true;
        p->cur = (Token){.kind = TOK_INVALID};
        return;
      }
      val = val * 10 + digit;
    }
    p->cur = (Token){.kind = TOK_NUM, .num = val};
    return;
  }
  if (isalpha((unsigned char)c) || c == '_') {
    Token t = {.kind = TOK_IDENT};
    size_t n = 0;
    while (isalnum((unsigned char)p->src[p->pos]) || p->src[p->pos] == '_') {
      if (n + 1 >= sizeof(t.text)) {
        p->error = true;
        p->cur = (Token){.kind = TOK_INVALID};
        return;
      }
      t.text[n++] = p->src[p->pos];
      ++p->pos;
    }
    t.text[n] = '\0';
    if (strcmp(t.text, "let") == 0)
      t.kind = TOK_LET;
    else if (strcmp(t.text, "if") == 0)
      t.kind = TOK_IF;
    else if (strcmp(t.text, "else") == 0)
      t.kind = TOK_ELSE;
    else if (strcmp(t.text, "while") == 0)
      t.kind = TOK_WHILE;
    else if (strcmp(t.text, "return") == 0)
      t.kind = TOK_RETURN;
    p->cur = t;
    return;
  }
  const char n = p->src[p->pos + 1];
  if (c == '=' && n == '=') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_EQ};
    return;
  }
  if (c == '!' && n == '=') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_NE};
    return;
  }
  if (c == '<' && n == '=') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_LE};
    return;
  }
  if (c == '>' && n == '=') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_GE};
    return;
  }
  if (c == '&' && n == '&') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_AND};
    return;
  }
  if (c == '|' && n == '|') {
    p->pos += 2;
    p->cur = (Token){.kind = TOK_OR};
    return;
  }
  ++p->pos;
  switch (c) {
  case '(':
    p->cur = (Token){.kind = TOK_LPAREN};
    break;
  case ')':
    p->cur = (Token){.kind = TOK_RPAREN};
    break;
  case '{':
    p->cur = (Token){.kind = TOK_LBRACE};
    break;
  case '}':
    p->cur = (Token){.kind = TOK_RBRACE};
    break;
  case ';':
    p->cur = (Token){.kind = TOK_SEMI};
    break;
  case ',':
    p->cur = (Token){.kind = TOK_COMMA};
    break;
  case '=':
    p->cur = (Token){.kind = TOK_ASSIGN};
    break;
  case '+':
    p->cur = (Token){.kind = TOK_PLUS};
    break;
  case '-':
    p->cur = (Token){.kind = TOK_MINUS};
    break;
  case '*':
    p->cur = (Token){.kind = TOK_STAR};
    break;
  case '/':
    p->cur = (Token){.kind = TOK_SLASH};
    break;
  case '%':
    p->cur = (Token){.kind = TOK_PERCENT};
    break;
  case '<':
    p->cur = (Token){.kind = TOK_LT};
    break;
  case '>':
    p->cur = (Token){.kind = TOK_GT};
    break;
  case '!':
    p->cur = (Token){.kind = TOK_BANG};
    break;
  default:
    p->cur = (Token){.kind = TOK_INVALID};
    p->error = true;
    break;
  }
}

static size_t emit(Parser *p, MtVmOp op, int64_t operand) {
  if (p->bc->length >= MT_SCRIPT_MAX_CODE) {
    p->error = true;
    return 0;
  }
  const size_t idx = p->bc->length++;
  p->bc->code[idx] = (MtVmInstr){.op = op, .operand = operand};
  return idx;
}

static bool expect(Parser *p, TokKind kind) {
  if (p->cur.kind != kind) {
    p->error = true;
    return false;
  }
  next_tok(p);
  return true;
}

static void copy_ident(char dst[32], const char *src) {
  size_t i = 0;
  for (; i < 31 && src[i] != '\0'; ++i)
    dst[i] = src[i];
  dst[i] = '\0';
}

static int find_or_add_var(Parser *p, const char *name, bool create) {
  for (size_t i = 0; i < p->bc->var_count; ++i) {
    if (strcmp(p->bc->var_names[i], name) == 0)
      return (int)i;
  }
  if (!create || p->bc->var_count >= MT_VM_VARS_MAX) {
    p->error = true;
    return -1;
  }
  const size_t slot = p->bc->var_count++;
  copy_ident(p->bc->var_names[slot], name);
  return (int)slot;
}

static int find_host(const Parser *p, const char *name) {
  if (!p->hosts)
    return -1;
  for (size_t i = 0; i < p->host_count; ++i) {
    if (p->hosts[i].name && strcmp(p->hosts[i].name, name) == 0)
      return (int)i;
  }
  return -1;
}

static void parse_expr(Parser *p);
static void parse_stmt(Parser *p);

static void parse_primary(Parser *p) {
  if (p->error)
    return;
  if (p->depth >= MT_SCRIPT_MAX_DEPTH) {
    p->error = true;
    return;
  }
  if (p->cur.kind == TOK_NUM) {
    emit(p, MT_VM_PUSH, p->cur.num);
    next_tok(p);
    return;
  }
  if (p->cur.kind == TOK_LPAREN) {
    ++p->depth;
    next_tok(p);
    parse_expr(p);
    expect(p, TOK_RPAREN);
    --p->depth;
    return;
  }
  if (p->cur.kind == TOK_IDENT) {
    char name[32];
    copy_ident(name, p->cur.text);
    next_tok(p);
    if (p->cur.kind == TOK_LPAREN) {
      const int hi = find_host(p, name);
      if (hi < 0) {
        p->error = true;
        return;
      }
      ++p->depth;
      next_tok(p);
      size_t argc = 0;
      if (p->cur.kind != TOK_RPAREN) {
        for (;;) {
          parse_expr(p);
          if (p->error) {
            --p->depth;
            return;
          }
          ++argc;
          if (argc > 16) {
            p->error = true;
            --p->depth;
            return;
          }
          if (p->cur.kind != TOK_COMMA)
            break;
          next_tok(p);
        }
      }
      expect(p, TOK_RPAREN);
      --p->depth;
      if (p->error || argc != p->hosts[hi].arity) {
        p->error = true;
        return;
      }
      emit(p, MT_VM_HOST_CALL, hi);
      return;
    }
    const int slot = find_or_add_var(p, name, false);
    if (slot >= 0)
      emit(p, MT_VM_LOAD, slot);
    return;
  }
  p->error = true;
}

static void parse_unary(Parser *p) {
  if (p->error)
    return;
  if (p->depth >= MT_SCRIPT_MAX_DEPTH) {
    p->error = true;
    return;
  }
  if (p->cur.kind == TOK_MINUS) {
    ++p->depth;
    next_tok(p);
    parse_unary(p);
    --p->depth;
    emit(p, MT_VM_NEG, 0);
    return;
  }
  if (p->cur.kind == TOK_BANG) {
    ++p->depth;
    next_tok(p);
    parse_unary(p);
    --p->depth;
    emit(p, MT_VM_NOT, 0);
    return;
  }
  parse_primary(p);
}

static void parse_mul(Parser *p) {
  parse_unary(p);
  while (!p->error && (p->cur.kind == TOK_STAR || p->cur.kind == TOK_SLASH ||
                       p->cur.kind == TOK_PERCENT)) {
    const TokKind op = p->cur.kind;
    next_tok(p);
    parse_unary(p);
    emit(p,
         op == TOK_STAR ? MT_VM_MUL : (op == TOK_SLASH ? MT_VM_DIV : MT_VM_MOD),
         0);
  }
}

static void parse_add(Parser *p) {
  parse_mul(p);
  while (!p->error && (p->cur.kind == TOK_PLUS || p->cur.kind == TOK_MINUS)) {
    const TokKind op = p->cur.kind;
    next_tok(p);
    parse_mul(p);
    emit(p, op == TOK_PLUS ? MT_VM_ADD : MT_VM_SUB, 0);
  }
}

static void parse_rel(Parser *p) {
  parse_add(p);
  while (!p->error && (p->cur.kind == TOK_LT || p->cur.kind == TOK_LE ||
                       p->cur.kind == TOK_GT || p->cur.kind == TOK_GE)) {
    const TokKind op = p->cur.kind;
    next_tok(p);
    parse_add(p);
    emit(p,
         op == TOK_LT
             ? MT_VM_LT
             : (op == TOK_LE ? MT_VM_LE : (op == TOK_GT ? MT_VM_GT : MT_VM_GE)),
         0);
  }
}

static void parse_eq(Parser *p) {
  parse_rel(p);
  while (!p->error && (p->cur.kind == TOK_EQ || p->cur.kind == TOK_NE)) {
    const TokKind op = p->cur.kind;
    next_tok(p);
    parse_rel(p);
    emit(p, op == TOK_EQ ? MT_VM_EQ : MT_VM_NE, 0);
  }
}

static void parse_and(Parser *p) {
  parse_eq(p);
  while (!p->error && p->cur.kind == TOK_AND) {
    next_tok(p);
    parse_eq(p);
    emit(p, MT_VM_AND, 0);
  }
}

static void parse_expr(Parser *p) {
  parse_and(p);
  while (!p->error && p->cur.kind == TOK_OR) {
    next_tok(p);
    parse_and(p);
    emit(p, MT_VM_OR, 0);
  }
}

static void parse_block(Parser *p) {
  if (p->error || p->depth >= MT_SCRIPT_MAX_DEPTH) {
    p->error = true;
    return;
  }
  if (!expect(p, TOK_LBRACE))
    return;
  ++p->depth;
  while (!p->error && p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
    parse_stmt(p);
  }
  --p->depth;
  expect(p, TOK_RBRACE);
}

static void parse_stmt(Parser *p) {
  if (p->error)
    return;
  if (p->cur.kind == TOK_LET) {
    next_tok(p);
    if (p->cur.kind != TOK_IDENT) {
      p->error = true;
      return;
    }
    const int slot = find_or_add_var(p, p->cur.text, true);
    next_tok(p);
    if (expect(p, TOK_ASSIGN)) {
      parse_expr(p);
      expect(p, TOK_SEMI);
      if (slot >= 0)
        emit(p, MT_VM_STORE, slot);
    }
    return;
  }
  if (p->cur.kind == TOK_IF) {
    next_tok(p);
    expect(p, TOK_LPAREN);
    parse_expr(p);
    expect(p, TOK_RPAREN);
    const size_t jz_idx = emit(p, MT_VM_JZ, 0);
    parse_block(p);
    if (p->cur.kind == TOK_ELSE) {
      next_tok(p);
      const size_t jmp_idx = emit(p, MT_VM_JMP, 0);
      if (!p->error)
        p->bc->code[jz_idx].operand = (int64_t)p->bc->length;
      parse_block(p);
      if (!p->error)
        p->bc->code[jmp_idx].operand = (int64_t)p->bc->length;
    } else if (!p->error) {
      p->bc->code[jz_idx].operand = (int64_t)p->bc->length;
    }
    return;
  }
  if (p->cur.kind == TOK_WHILE) {
    next_tok(p);
    const size_t loop_start = p->bc->length;
    expect(p, TOK_LPAREN);
    parse_expr(p);
    expect(p, TOK_RPAREN);
    const size_t jz_idx = emit(p, MT_VM_JZ, 0);
    parse_block(p);
    emit(p, MT_VM_JMP, (int64_t)loop_start);
    if (!p->error)
      p->bc->code[jz_idx].operand = (int64_t)p->bc->length;
    return;
  }
  if (p->cur.kind == TOK_RETURN) {
    next_tok(p);
    parse_expr(p);
    expect(p, TOK_SEMI);
    emit(p, MT_VM_HALT, 0);
    return;
  }
  if (p->cur.kind == TOK_IDENT) {
    char name[32];
    copy_ident(name, p->cur.text);
    const size_t saved_pos = p->pos;
    const Token saved_tok = p->cur;
    next_tok(p);
    if (p->cur.kind == TOK_ASSIGN) {
      const int slot = find_or_add_var(p, name, false);
      next_tok(p);
      parse_expr(p);
      expect(p, TOK_SEMI);
      if (slot >= 0)
        emit(p, MT_VM_STORE, slot);
      return;
    }
    /* Not an assignment: rewind and parse expression statement (e.g. host
     * call). */
    p->pos = saved_pos;
    p->cur = saved_tok;
    parse_expr(p);
    expect(p, TOK_SEMI);
    emit(p, MT_VM_POP, 0);
    return;
  }
  p->error = true;
}

MtResult mt_script_compile(const char *source, const MtVmHostBinding *hosts,
                           size_t host_count, MtScriptBytecode *out) {
  if (!source || !out || host_count > MT_SCRIPT_MAX_HOSTS ||
      (host_count > 0 && !hosts)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < host_count; ++i) {
    if (!hosts[i].name || hosts[i].name[0] == '\0' || hosts[i].arity > 16)
      return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtScriptBytecode){0};
  Parser p = {
      .src = source,
      .pos = 0,
      .bc = out,
      .hosts = hosts,
      .host_count = host_count,
      .error = false,
  };
  next_tok(&p);
  while (!p.error && p.cur.kind != TOK_EOF) {
    parse_stmt(&p);
  }
  if (p.error || out->length == 0) {
    *out = (MtScriptBytecode){0};
    return MT_ERROR_INVALID_ARGUMENT;
  }
  /* Always append a sentinel HALT so forward jumps to block ends stay in
   * bounds (e.g. `if (0) { return 1; }`). */
  emit(&p, MT_VM_HALT, 0);
  if (p.error) {
    *out = (MtScriptBytecode){0};
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return MT_SUCCESS;
}

int mt_script_find_var(const MtScriptBytecode *bc, const char *name) {
  if (!bc || !name)
    return -1;
  for (size_t i = 0; i < bc->var_count; ++i) {
    if (strcmp(bc->var_names[i], name) == 0)
      return (int)i;
  }
  return -1;
}

MtResult mt_script_eval(const char *source, const MtVmContext *ctx,
                        size_t max_steps, MtVmResult *out) {
  if (!source || !out || max_steps == 0)
    return MT_ERROR_INVALID_ARGUMENT;
  MtScriptBytecode bc;
  const MtResult cr = mt_script_compile(source, ctx ? ctx->hosts : NULL,
                                        ctx ? ctx->host_count : 0, &bc);
  if (cr != MT_SUCCESS)
    return cr;
  return mt_vm_run_ctx((MtVmProgram){.code = bc.code,
                                     .length = bc.length,
                                     .max_steps = max_steps},
                       ctx, out);
}
