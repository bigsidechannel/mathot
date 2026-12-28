#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t ai_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

void studio_ai_bank_init(StudioAiBank *b) {
  if (b)
    memset(b, 0, sizeof *b);
}

void studio_ai_bank_clear(StudioAiBank *b) {
  if (b)
    b->count = 0;
}

int studio_ai_bank_find(const StudioAiBank *b, uint64_t node_id) {
  if (!b || node_id == 0U)
    return -1;
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].node_id == node_id)
      return i;
  }
  return -1;
}

int studio_ai_bank_set(StudioAiBank *b, StudioAiAgent agent) {
  if (!b || agent.node_id == 0U)
    return -1;
  if ((int)agent.mode < STUDIO_AI_CHASE || (int)agent.mode > STUDIO_AI_FLEE)
    return -1;
  if (!isfinite(agent.speed) || agent.speed <= 0.0f)
    agent.speed = 2.2f;
  if (!isfinite(agent.aggro_radius) || agent.aggro_radius < 0.0f)
    agent.aggro_radius = 0.0f;
  agent.path_len = 0;
  agent.replan_tick = 0U;
  const int existing = studio_ai_bank_find(b, agent.node_id);
  if (existing >= 0) {
    b->items[existing] = agent;
    return existing;
  }
  if (b->count >= STUDIO_AI_AGENTS_MAX)
    return -1;
  b->items[b->count] = agent;
  return b->count++;
}

bool studio_ai_bank_remove(StudioAiBank *b, uint64_t node_id) {
  const int idx = studio_ai_bank_find(b, node_id);
  if (idx < 0)
    return false;
  if (idx + 1 < b->count) {
    memmove(&b->items[idx], &b->items[idx + 1],
            (size_t)(b->count - idx - 1) * sizeof(StudioAiAgent));
  }
  b->count--;
  return true;
}

uint64_t studio_ai_bank_hash(const StudioAiBank *b, uint64_t seed) {
  if (!b)
    return seed;
  uint64_t h = ai_fnv(seed, &b->count, sizeof b->count);
  for (int i = 0; i < b->count && i < STUDIO_AI_AGENTS_MAX; ++i) {
    const StudioAiAgent *a = &b->items[i];
    h = ai_fnv(h, &a->node_id, sizeof a->node_id);
    h = ai_fnv(h, &a->target_id, sizeof a->target_id);
    h = ai_fnv(h, &a->mode, sizeof a->mode);
    h = ai_fnv(h, &a->speed, sizeof a->speed);
    h = ai_fnv(h, &a->aggro_radius, sizeof a->aggro_radius);
    h = ai_fnv(h, &a->patrol_a, sizeof a->patrol_a);
    h = ai_fnv(h, &a->patrol_b, sizeof a->patrol_b);
  }
  return h;
}

bool studio_ai_bank_write_fp(const StudioAiBank *b, FILE *fp) {
  if (!b || !fp)
    return false;
  bool ok = fprintf(fp, "mathot-ai-v1\ncount=%d\n", b->count) >= 0;
  for (int i = 0; ok && i < b->count && i < STUDIO_AI_AGENTS_MAX; ++i) {
    const StudioAiAgent *a = &b->items[i];
    ok = fprintf(fp, "agent=%llu|%llu|%d|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f\n",
                 (unsigned long long)a->node_id,
                 (unsigned long long)a->target_id, (int)a->mode,
                 (double)a->speed, (double)a->aggro_radius,
                 (double)a->patrol_a.x, (double)a->patrol_a.y,
                 (double)a->patrol_b.x, (double)a->patrol_b.y) >= 0;
  }
  return ok;
}

bool studio_ai_bank_save(const StudioAiBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.ai", scene_path) >= (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_ai_bank_write_fp(b, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

int studio_ai_bank_load(StudioAiBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.ai", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof line, fp) || strncmp(line, "mathot-ai-v1", 12) != 0 ||
      (line[12] != '\n' && line[12] != '\r' && line[12] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioAiBank parsed;
  studio_ai_bank_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "count=", 6) == 0)
      continue;
    if (strncmp(line, "agent=", 6) == 0) {
      unsigned long long nid = 0, tid = 0;
      int mode = 0;
      StudioAiAgent ag = {0};
      if (sscanf(line + 6, "%llu|%llu|%d|%f|%f|%f|%f|%f|%f", &nid, &tid, &mode,
                 &ag.speed, &ag.aggro_radius, &ag.patrol_a.x, &ag.patrol_a.y,
                 &ag.patrol_b.x, &ag.patrol_b.y) != 9 ||
          nid == 0 || mode < STUDIO_AI_CHASE || mode > STUDIO_AI_FLEE ||
          !isfinite(ag.speed) || ag.speed <= 0.0f ||
          !isfinite(ag.aggro_radius) || ag.aggro_radius < 0.0f) {
        ok = false;
        break;
      }
      ag.node_id = (uint64_t)nid;
      ag.target_id = (uint64_t)tid;
      ag.mode = (StudioAiMode)mode;
      ag.patrol_to_b = true;
      if (studio_ai_bank_set(&parsed, ag) < 0)
        ok = false;
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok)
    return -1;
  *b = parsed;
  return 1;
}

static const char *skip_ws(const char *s) {
  while (*s == ' ' || *s == '\t')
    ++s;
  return s;
}

bool studio_vm_assemble_text(const char *src, MtVmInstr *out, size_t cap,
                             size_t *out_len, char *err, size_t err_cap) {
  if (err && err_cap > 0)
    err[0] = '\0';
  if (!src || !out || cap == 0 || !out_len)
    return false;
  size_t len = 0;
  const char *p = src;
  int line_no = 0;
  while (*p) {
    ++line_no;
    const char *end = p;
    while (*end && *end != '\n' && *end != '\r')
      ++end;
    const size_t raw_n = (size_t)(end - p);
    char line[160];
    if (raw_n >= sizeof line) {
      if (err && err_cap > 0)
        SDL_snprintf(err, err_cap, "Line %d too long", line_no);
      return false;
    }
    memcpy(line, p, raw_n);
    line[raw_n] = '\0';
    p = end;
    while (*p == '\r' || *p == '\n')
      ++p;

    const char *s = skip_ws(line);
    if (!*s || *s == '#')
      continue;
    char op_tok[16];
    size_t oi = 0;
    while (*s && *s != ' ' && *s != '\t' && *s != '#' &&
           oi + 1 < sizeof op_tok) {
      op_tok[oi++] = *s++;
    }
    op_tok[oi] = '\0';
    s = skip_ws(s);
    const bool has_arg = (*s != '\0' && *s != '#');
    int64_t arg = 0;
    if (has_arg) {
      char *endp = NULL;
      arg = (int64_t)SDL_strtoll(s, &endp, 10);
      if (endp == s) {
        if (err && err_cap > 0)
          SDL_snprintf(err, err_cap, "Line %d invalid operand", line_no);
        return false;
      }
    }
    if (len >= cap) {
      if (err && err_cap > 0)
        SDL_snprintf(err, err_cap, "Program exceeds %zu instructions", cap);
      return false;
    }
    MtVmInstr ins = {0};
    if (SDL_strcasecmp(op_tok, "HALT") == 0) {
      ins.op = MT_VM_HALT;
    } else if (SDL_strcasecmp(op_tok, "ADD") == 0) {
      ins.op = MT_VM_ADD;
    } else if (SDL_strcasecmp(op_tok, "SUB") == 0) {
      ins.op = MT_VM_SUB;
    } else if (SDL_strcasecmp(op_tok, "MUL") == 0) {
      ins.op = MT_VM_MUL;
    } else if (SDL_strcasecmp(op_tok, "LT") == 0) {
      ins.op = MT_VM_LT;
    } else if (SDL_strcasecmp(op_tok, "PUSH") == 0 && has_arg) {
      ins.op = MT_VM_PUSH;
      ins.operand = arg;
    } else if (SDL_strcasecmp(op_tok, "LOAD") == 0 && has_arg && arg >= 0 &&
               arg < MT_VM_VARS_MAX) {
      ins.op = MT_VM_LOAD;
      ins.operand = arg;
    } else if (SDL_strcasecmp(op_tok, "STORE") == 0 && has_arg && arg >= 0 &&
               arg < MT_VM_VARS_MAX) {
      ins.op = MT_VM_STORE;
      ins.operand = arg;
    } else if (SDL_strcasecmp(op_tok, "JMP") == 0 && has_arg && arg >= 0) {
      ins.op = MT_VM_JMP;
      ins.operand = arg;
    } else if (SDL_strcasecmp(op_tok, "JZ") == 0 && has_arg && arg >= 0) {
      ins.op = MT_VM_JZ;
      ins.operand = arg;
    } else {
      if (err && err_cap > 0)
        SDL_snprintf(err, err_cap, "Line %d bad opcode '%s'", line_no, op_tok);
      return false;
    }
    out[len++] = ins;
  }
  if (len == 0) {
    if (err && err_cap > 0)
      SDL_snprintf(err, err_cap, "Empty VM program");
    return false;
  }
  for (size_t i = 0; i < len; ++i) {
    if ((out[i].op == MT_VM_JMP || out[i].op == MT_VM_JZ) &&
        (out[i].operand < 0 || (size_t)out[i].operand >= len)) {
      if (err && err_cap > 0)
        SDL_snprintf(err, err_cap, "Jump target out of range at %zu", i);
      return false;
    }
  }
  *out_len = len;
  return true;
}

bool studio_vm_load_file(StudioScriptVm *vm, const char *path) {
  if (!vm || !path || !path[0])
    return false;
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    SDL_strlcpy(vm->last_error, "Cannot open .mtvm file",
                sizeof vm->last_error);
    return false;
  }
  char buf[16384];
  const size_t n = fread(buf, 1, sizeof buf - 1, fp);
  const bool eof_ok = feof(fp) && !ferror(fp);
  fclose(fp);
  if (!eof_ok) {
    SDL_strlcpy(vm->last_error, "Failed reading .mtvm file",
                sizeof vm->last_error);
    return false;
  }
  buf[n] = '\0';
  MtVmInstr tmp_code[STUDIO_VM_CODE_MAX];
  size_t tmp_len = 0;
  char err[96] = "";
  if (!studio_vm_assemble_text(buf, tmp_code, STUDIO_VM_CODE_MAX, &tmp_len, err,
                               sizeof err)) {
    SDL_strlcpy(vm->last_error, err[0] ? err : "VM assemble failed",
                sizeof vm->last_error);
    return false;
  }
  memcpy(vm->code, tmp_code, tmp_len * sizeof(MtVmInstr));
  vm->length = tmp_len;
  if (vm->path != path)
    SDL_strlcpy(vm->path, path, sizeof vm->path);
  vm->loaded = true;
  vm->reload_count++;
  vm->last_error[0] = '\0';
  bool dummy_changed = false;
  (void)mt_hotreload_check(path, &vm->stamp, &dummy_changed);
  return true;
}

bool studio_vm_poll_reload(StudioScriptVm *vm) {
  if (!vm || !vm->loaded || !vm->path[0])
    return false;
  bool changed = false;
  if (mt_hotreload_check(vm->path, &vm->stamp, &changed) != MT_SUCCESS ||
      !changed)
    return false;
  return studio_vm_load_file(vm, vm->path);
}

bool studio_vm_write_starter(const char *project_dir, char *out_path,
                             size_t cap) {
  if (!project_dir || !project_dir[0] || !out_path || cap == 0)
    return false;
  char scripts_dir[1100];
  if (SDL_snprintf(scripts_dir, sizeof scripts_dir, "%s/scripts",
                   project_dir) >= (int)sizeof scripts_dir ||
      SDL_snprintf(out_path, cap, "%s/scene.mtvm", scripts_dir) >= (int)cap)
    return false;
  (void)SDL_CreateDirectory(scripts_dir);
  FILE *fp = fopen(out_path, "wb");
  if (!fp)
    return false;
  static const char starter[] =
      "# Mathot MtScriptVm starter\n"
      "# vars: 0=score, 1=px_mm, 2=py_mm, 3=tick, 6=keys, 7=score_delta\n"
      "PUSH 0\n"
      "STORE 7\n"
      "HALT\n";
  const bool ok =
      fwrite(starter, 1, sizeof starter - 1, fp) == sizeof starter - 1 &&
      fflush(fp) == 0;
  if (fclose(fp) != 0 || !ok)
    return false;
  return true;
}

MtResult studio_vm_exec(StudioScriptVm *vm, const int64_t init_vars[8],
                        size_t max_steps) {
  if (!vm || !vm->loaded || vm->length == 0 || max_steps == 0)
    return MT_ERROR_INVALID_ARGUMENT;
  /* mt_vm_run sıfırlanmış vars dizisiyle başlar; giriş yazmaçlarını başa ekle.
   */
  MtVmInstr prog[STUDIO_VM_CODE_MAX + 16];
  size_t pre = 0;
  if (init_vars) {
    for (int k = 0; k < 8; ++k) {
      prog[pre++] = (MtVmInstr){.op = MT_VM_PUSH, .operand = init_vars[k]};
      prog[pre++] = (MtVmInstr){.op = MT_VM_STORE, .operand = k};
    }
  }
  for (size_t i = 0; i < vm->length; ++i) {
    MtVmInstr ins = vm->code[i];
    if (ins.op == MT_VM_JMP || ins.op == MT_VM_JZ)
      ins.operand += (int64_t)pre;
    prog[pre + i] = ins;
  }
  MtVmResult out = {0};
  const MtResult res = mt_vm_run((MtVmProgram){.code = prog,
                                               .length = pre + vm->length,
                                               .max_steps = max_steps + pre},
                                 &out);
  if (res == MT_SUCCESS) {
    vm->last_result = out;
    vm->last_error[0] = '\0';
  } else {
    SDL_strlcpy(vm->last_error, "VM execution error or step limit",
                sizeof vm->last_error);
  }
  return res;
}
