#include "editor_internal.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char kStarterScript[] = "// Mathot Script 2.0 starter\n"
                                     "fn bonus(v: int) -> int {\n"
                                     "  let boosted: int = v * 2;\n"
                                     "  return boosted + 5;\n"
                                     "}\n"
                                     "let base: int = 10;\n"
                                     "let total: int = bonus(base);\n"
                                     "return total;\n";

typedef struct {
  float left;
  float right;
  float x;
  float y;
  float row_h;
  float gap_x;
  float gap_y;
} ScriptFlow;

static MtRect sflow_next(ScriptFlow *f, float bw) {
  if (f->x > f->left + 0.5f && f->x + bw > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, bw, f->row_h);
  f->x += bw + f->gap_x;
  return r;
}

static uint32_t syn_color(const StudioTheme *th, MtSyntaxKind kind) {
  switch (kind) {
  case MT_SYN_KEYWORD:
    return th->focus;
  case MT_SYN_TYPE:
    return th->axis_rotation;
  case MT_SYN_NUMBER:
    return th->play;
  case MT_SYN_STRING:
    return th->pause;
  case MT_SYN_COMMENT:
    return th->text_muted;
  case MT_SYN_OPERATOR:
    return th->text_secondary;
  case MT_SYN_IDENT:
  case MT_SYN_PLAIN:
  default:
    return th->text_primary;
  }
}

void studio_status_script(Studio *s, const char *file_path, MtScriptLineCol loc,
                          const char *text) {
  if (!s || !text)
    return;
  studio_status_node(s, 0U, text);
  if (s->log_count > 0) {
    s->log_script_lines[0] = loc.line;
    s->log_script_cols[0] = loc.col > 0U ? loc.col : 1U;
    SDL_strlcpy(s->log_script_files[0],
                (file_path && file_path[0]) ? file_path : "main.mt2",
                sizeof(s->log_script_files[0]));
  }
}

static void push_script_diag(Studio *s, const MtScript2Error *err) {
  if (!s || !s->edit || !err || err->line == 0U)
    return;
  const char *fname = s->edit->script_doc.path[0] != '\0'
                          ? s->edit->script_doc.path
                          : "scripts/main.mt2";
  char msg[128] = {0};
  SDL_snprintf(msg, sizeof(msg), "[!] Script L%u:%u %s", (unsigned)err->line,
               (unsigned)(err->column > 0U ? err->column : 1U), err->message);
  if (s->edit->diag_count >= DIAG_MAX) {
    for (int i = 1; i < DIAG_MAX; ++i)
      s->edit->diags[i - 1] = s->edit->diags[i];
    s->edit->diag_count = DIAG_MAX - 1;
  }
  DiagEntry *e = &s->edit->diags[s->edit->diag_count++];
  e->node_id = 0U;
  e->script_line = err->line;
  e->script_col = err->column > 0U ? err->column : 1U;
  SDL_strlcpy(e->script_file, fname, sizeof(e->script_file));
  SDL_strlcpy(e->message, msg, sizeof(e->message));
  s->edit->diag_selected = s->edit->diag_count - 1;
  studio_status_script(
      s, fname, (MtScriptLineCol){.line = err->line, .col = e->script_col},
      msg);
}

static void ensure_line_visible(Studio *s, uint32_t line) {
  if (!s || !s->edit || line == 0U)
    return;
  const int idx = (int)line - 1;
  if (idx < s->edit->script_scroll_line)
    s->edit->script_scroll_line = idx;
  else if (idx > s->edit->script_scroll_line + 12)
    s->edit->script_scroll_line = idx - 6;
  if (s->edit->script_scroll_line < 0)
    s->edit->script_scroll_line = 0;
}

static void recompile_now(Studio *s) {
  if (!s || !s->edit || !s->edit->script_inited)
    return;
  bool recompiled = false;
  const MtResult res = mt_script_session_compile_if_dirty(
      &s->edit->script_sess, &s->edit->script_doc, NULL, &recompiled);
  if (res != MT_SUCCESS && recompiled) {
    push_script_diag(s, &s->edit->script_sess.last_err);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "[!] L%u:%u %s", (unsigned)s->edit->script_sess.last_err.line,
                 (unsigned)s->edit->script_sess.last_err.column,
                 s->edit->script_sess.last_err.message);
  }
}

void studio_script_init(Studio *s) {
  if (!s || !s->edit || s->edit->script_inited)
    return;
  if (mt_script_doc_init(&s->edit->script_doc) != MT_SUCCESS)
    return;
  mt_script_session_init(&s->edit->script_sess);
  s->edit->script_inited = true;
  s->edit->script_scroll_line = 0;
  s->edit->script_find_open = false;
  s->edit->script_focus_input = 0;
  s->edit->script_selected_frame = 0U;
  s->edit->script_last_match_count = 0;
  s->edit->script_output[0] = '\0';
  if (mt_script_doc_set_text(&s->edit->script_doc, kStarterScript,
                             SDL_strlen(kStarterScript)) == MT_SUCCESS) {
    SDL_strlcpy(s->edit->script_doc.path, "scripts/main.mt2",
                sizeof(s->edit->script_doc.path));
    recompile_now(s);
  }
}

void studio_script_free(Studio *s) {
  if (!s || !s->edit || !s->edit->script_inited)
    return;
  mt_script_session_free(&s->edit->script_sess);
  mt_script_doc_free(&s->edit->script_doc);
  s->edit->script_inited = false;
}

void studio_script_open(Studio *s) {
  if (!s || !s->edit)
    return;
  studio_script_init(s);
  s->shell_menu = 0;
  s->hub_open = false;
  s->palette_open = false;
  s->script_open = true;
  s->edit->script_focus_input = 0;
  if (s->window)
    (void)SDL_StartTextInput(s->window);
  recompile_now(s);
  studio_status(s,
                "Script 2.0 Editor open. Ctrl+S Save, F5 Run, F9 Breakpoint.");
}

void studio_script_close(Studio *s) {
  if (!s || !s->edit)
    return;
  s->script_open = false;
  s->edit->script_focus_input = 0;
  if (s->window && !s->editing && !s->searching_tree && !s->searching_assets &&
      !s->palette_open)
    (void)SDL_StopTextInput(s->window);
  studio_status(s, "Returned to 2D viewport.");
}

void studio_script_toggle(Studio *s) {
  if (!s)
    return;
  if (s->script_open)
    studio_script_close(s);
  else
    studio_script_open(s);
}

void studio_script_jump_to(Studio *s, const char *file_path,
                           MtScriptLineCol loc) {
  if (!s || !s->edit)
    return;
  studio_script_open(s);
  if (file_path && file_path[0] &&
      SDL_strcmp(file_path, s->edit->script_doc.path) != 0) {
    (void)mt_script_doc_load_file(&s->edit->script_doc, file_path);
    recompile_now(s);
  }
  const uint32_t safe_line = loc.line > 0U ? loc.line : 1U;
  const uint32_t safe_col = loc.col > 0U ? loc.col : 1U;
  (void)mt_script_doc_set_cursor_line_col(
      &s->edit->script_doc,
      (MtScriptLineCol){.line = safe_line, .col = safe_col});
  ensure_line_visible(s, safe_line);
  char msg[128] = {0};
  SDL_snprintf(msg, sizeof(msg), "Jumped to script line %u, col %u.",
               (unsigned)safe_line, (unsigned)safe_col);
  studio_status(s, msg);
}

static bool script_save_current(Studio *s) {
  if (!s || !s->edit || !s->edit->script_inited)
    return false;
  char target[MT_SCRIPT_PATH_MAX] = {0};
  if (s->edit->script_doc.path[0] != '\0' &&
      SDL_strstr(s->edit->script_doc.path, "/") != NULL &&
      SDL_strcmp(s->edit->script_doc.path, "scripts/main.mt2") != 0) {
    SDL_strlcpy(target, s->edit->script_doc.path, sizeof(target));
  } else if (s->has_project && s->project_dir[0] != '\0') {
    char sdir[1100] = {0};
    SDL_snprintf(sdir, sizeof(sdir), "%s/scripts", s->project_dir);
    (void)SDL_CreateDirectory(sdir);
    if (SDL_snprintf(target, sizeof(target), "%s/main.mt2", sdir) >=
        (int)sizeof(target))
      return false;
  } else {
    SDL_strlcpy(target, "main.mt2", sizeof(target));
  }
  const MtResult res = mt_script_doc_save_file(&s->edit->script_doc, target);
  if (res == MT_SUCCESS) {
    char msg[192] = {0};
    SDL_snprintf(msg, sizeof(msg), "Saved script: %s", target);
    SDL_strlcpy(s->edit->script_output, msg, sizeof(s->edit->script_output));
    studio_status(s, msg);
    return true;
  }
  SDL_strlcpy(s->edit->script_output, "[!] Failed to save script file.",
              sizeof(s->edit->script_output));
  studio_status(s, "[!] Failed to save script file.");
  return false;
}

static void script_run_now(Studio *s) {
  MtScriptSession *sess = &s->edit->script_sess;
  const MtResult res = mt_script_session_run(sess, &s->edit->script_doc, NULL,
                                             mt_vm2_sandbox_default());
  if (res == MT_SUCCESS) {
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "OK · result=%lld · steps=%zu · %.2f ms",
                 (long long)sess->vm.result, sess->vm.total_steps,
                 sess->last_compile_ms);
    studio_status(s, s->edit->script_output);
  } else {
    push_script_diag(s, &sess->last_err);
    ensure_line_visible(s, sess->last_err.line);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "[!] L%u:%u %s", (unsigned)sess->last_err.line,
                 (unsigned)sess->last_err.column, sess->last_err.message);
  }
}

static void script_debug_continue(Studio *s) {
  MtScriptSession *sess = &s->edit->script_sess;
  MtResult res = MT_SUCCESS;
  if (!sess->debugging) {
    res = mt_script_session_debug_start(sess, &s->edit->script_doc, NULL,
                                        mt_vm2_sandbox_default());
  } else {
    res = mt_script_session_debug_step(sess, NULL, MT_VM2_STEP_CONTINUE);
  }
  if (res != MT_SUCCESS) {
    push_script_diag(s, &sess->last_err);
    ensure_line_visible(s, sess->last_err.line);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "[!] Fault L%u: %s", (unsigned)sess->last_err.line,
                 sess->last_err.message);
    return;
  }
  if (sess->debugging) {
    s->edit->script_selected_frame = 0U;
    ensure_line_visible(s, sess->active_line);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "Paused at line %u · stack=%zu", (unsigned)sess->active_line,
                 sess->stack_count);
  } else {
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "Finished · result=%lld · steps=%zu",
                 (long long)sess->vm.result, sess->vm.total_steps);
  }
  studio_status(s, s->edit->script_output);
}

static void script_do_step(Studio *s, MtVm2StepMode mode) {
  MtScriptSession *sess = &s->edit->script_sess;
  if (!sess->debugging) {
    script_debug_continue(s);
    return;
  }
  const MtResult res = mt_script_session_debug_step(sess, NULL, mode);
  if (res != MT_SUCCESS) {
    push_script_diag(s, &sess->last_err);
    ensure_line_visible(s, sess->last_err.line);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "[!] Fault L%u: %s", (unsigned)sess->last_err.line,
                 sess->last_err.message);
    return;
  }
  if (sess->debugging) {
    s->edit->script_selected_frame = 0U;
    ensure_line_visible(s, sess->active_line);
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "Stopped at line %u · stack=%zu", (unsigned)sess->active_line,
                 sess->stack_count);
  } else {
    SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                 "Finished · result=%lld", (long long)sess->vm.result);
  }
  studio_status(s, s->edit->script_output);
}

typedef struct {
  float x_start;
  float mid_y;
  float clip_right;
} ScriptLineLayout;

static void script_draw_line_tokens(Studio *s, ScriptLineLayout layout,
                                    const char *line_buf, size_t line_len) {
  const StudioTheme *th = studio_theme_current();
  MtSyntaxSpan spans[MT_SCRIPT_SPANS_MAX];
  const size_t nspans =
      mt_script_tokenize_line(line_buf, line_len, spans, MT_SCRIPT_SPANS_MAX);
  float x = layout.x_start;
  char chunk[256];
  for (size_t i = 0U; i < nspans && x < layout.clip_right; ++i) {
    size_t off = (size_t)spans[i].start;
    size_t rem = (size_t)spans[i].length;
    const uint32_t col = syn_color(th, spans[i].kind);
    while (rem > 0U && x < layout.clip_right) {
      const size_t take = rem < sizeof(chunk) - 1U ? rem : sizeof(chunk) - 1U;
      for (size_t k = 0U; k < take; ++k)
        chunk[k] = line_buf[off + k];
      chunk[take] = '\0';
      const float tw = studio_ui_text_width(s, 0, chunk);
      studio_ui_label(s, x, layout.mid_y, 0, col, chunk,
                      fmaxf(1.0f, layout.clip_right - x));
      x += tw;
      off += take;
      rem -= take;
    }
  }
}

void studio_script_draw(Studio *s) {
  if (!s || !s->edit || !s->script_open)
    return;
  studio_script_init(s);
  const StudioTheme *th = studio_theme_current();
  const MtRect vp = s->layout.viewport;
  studio_ui_box(s, vp, th->background);

  MtScriptDoc *doc = &s->edit->script_doc;
  MtScriptSession *sess = &s->edit->script_sess;

  /* Toolbar inside Script Editor (FlowRow wraps cleanly on 960x660). */
  ScriptFlow flow = {
      .left = vp.x + 8.0f,
      .right = vp.x + vp.width - 8.0f,
      .x = vp.x + 8.0f,
      .y = vp.y + 6.0f,
      .row_h = 22.0f,
      .gap_x = 4.0f,
      .gap_y = 4.0f,
  };
  studio_ui_ui_button(s, sflow_next(&flow, 44.0f), SCRIPT_RUN, 0, -1, "Run",
                      false, false, BTN_PLAY);
  studio_ui_ui_button(s, sflow_next(&flow, sess->debugging ? 48.0f : 44.0f),
                      SCRIPT_DEBUG, 0, -1, sess->debugging ? "Cont" : "Dbg",
                      sess->debugging, false, BTN_PRIMARY);
  studio_ui_ui_button(s, sflow_next(&flow, 48.0f), SCRIPT_STEP_OVER, 0, -1,
                      "Over", false, !sess->debugging, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 44.0f), SCRIPT_STEP_INTO, 0, -1,
                      "Into", false, !sess->debugging, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 42.0f), SCRIPT_STEP_OUT, 0, -1,
                      "Out", false, !sess->debugging, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 46.0f), SCRIPT_DEBUG_STOP, 0, -1,
                      "Stop", false, !sess->debugging, BTN_STOP);
  studio_ui_ui_button(s, sflow_next(&flow, 48.0f), SCRIPT_SAVE, 0, -1, "Save",
                      mt_script_doc_is_dirty(doc), false, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 46.0f), SCRIPT_FIND_TOGGLE, 0, -1,
                      "Find", s->edit->script_find_open, false, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 48.0f), SCRIPT_UNDO, 0, -1, "Undo",
                      false, doc->undo_cursor == 0U, BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 48.0f), SCRIPT_REDO, 0, -1, "Redo",
                      false, doc->undo_cursor + 1U >= doc->undo_count,
                      BTN_DEFAULT);
  studio_ui_ui_button(s, sflow_next(&flow, 54.0f), SCRIPT_CLOSE, 0, -1, "Close",
                      false, false, BTN_DEFAULT);

  float top_y = flow.y + flow.row_h + 6.0f;
  studio_ui_box(s, studio_ui_area(vp.x, top_y - 1.0f, vp.width, 1.0f),
                th->separator);

  /* Optional Find / Replace strip. */
  if (s->edit->script_find_open) {
    const float fw = fmaxf(80.0f, fminf(150.0f, (vp.width - 180.0f) * 0.5f));
    const MtRect qbox = studio_ui_area(vp.x + 8.0f, top_y + 4.0f, fw, 22.0f);
    if (s->edit->script_focus_input == 1)
      studio_ui_focus_framed(s, qbox, th->radius_control, th->surface);
    else
      studio_ui_rounded_framed(s, qbox, th->radius_control, th->surface,
                               th->border);
    studio_ui_label(
        s, qbox.x + 6.0f, qbox.y + 11.0f, 0,
        s->edit->script_find_buf[0] ? th->text_primary : th->text_muted,
        s->edit->script_find_buf[0] ? s->edit->script_find_buf : "Find...",
        qbox.width - 12.0f);

    const MtRect rbox =
        studio_ui_area(qbox.x + qbox.width + 4.0f, top_y + 4.0f, fw, 22.0f);
    if (s->edit->script_focus_input == 2)
      studio_ui_focus_framed(s, rbox, th->radius_control, th->surface);
    else
      studio_ui_rounded_framed(s, rbox, th->radius_control, th->surface,
                               th->border);
    studio_ui_label(s, rbox.x + 6.0f, rbox.y + 11.0f, 0,
                    s->edit->script_replace_buf[0] ? th->text_primary
                                                   : th->text_muted,
                    s->edit->script_replace_buf[0] ? s->edit->script_replace_buf
                                                   : "Replace...",
                    rbox.width - 12.0f);

    float bx = rbox.x + rbox.width + 4.0f;
    studio_ui_button(s, studio_ui_area(bx, top_y + 4.0f, 44.0f, 22.0f),
                     SCRIPT_FIND_NEXT, 0, -1, "Next", false);
    bx += 48.0f;
    studio_ui_button(s, studio_ui_area(bx, top_y + 4.0f, 42.0f, 22.0f),
                     SCRIPT_REPLACE_ONE, 0, -1, "Rep", false);
    bx += 46.0f;
    studio_ui_button(s, studio_ui_area(bx, top_y + 4.0f, 40.0f, 22.0f),
                     SCRIPT_REPLACE_ALL, 0, -1, "All", false);
    bx += 44.0f;
    if (vp.x + vp.width - bx >= 40.0f) {
      char mbuf[24] = {0};
      SDL_snprintf(mbuf, sizeof(mbuf), "%d", s->edit->script_last_match_count);
      studio_ui_label(s, bx + 4.0f, top_y + 15.0f, 0, th->text_secondary, mbuf,
                      vp.x + vp.width - bx - 8.0f);
    }
    top_y += 30.0f;
    studio_ui_box(s, studio_ui_area(vp.x, top_y - 1.0f, vp.width, 1.0f),
                  th->separator);
  }

  /* Header status strip: file name, cursor line:col, compile ms. */
  MtScriptPos cpos = {0};
  (void)mt_script_doc_cursor_pos(doc, &cpos);
  char hdr[192] = {0};
  SDL_snprintf(hdr, sizeof(hdr), "%s%s  ·  L%u:%u  ·  %.2f ms  ·  %s",
               doc->path[0] ? doc->path : "main.mt2",
               mt_script_doc_is_dirty(doc) ? " *" : "", (unsigned)cpos.line,
               (unsigned)cpos.column, sess->last_compile_ms,
               sess->compile_ok ? "OK" : "[!] Error");
  studio_ui_box(s, studio_ui_area(vp.x, top_y, vp.width, 22.0f), th->panel);
  studio_ui_label(s, vp.x + 10.0f, top_y + 11.0f, 0,
                  sess->compile_ok ? th->text_secondary : th->stop, hdr,
                  fmaxf(40.0f, vp.width - 20.0f));
  if (!sess->compile_ok)
    s->non_color_error_drawn = true;
  top_y += 22.0f;

  /* Bottom debugger watch pane. */
  const float dbg_h = fminf(126.0f, fmaxf(88.0f, (vp.height * 0.24f)));
  const float code_h = fmaxf(60.0f, (vp.y + vp.height) - top_y - dbg_h);
  const float row_h = 18.0f;
  const int vis_lines = SDL_max(1, (int)(code_h / row_h));
  const int total_lines = (int)mt_script_doc_line_count(doc);
  const int max_scroll = SDL_max(0, total_lines - vis_lines);
  if (s->edit->script_scroll_line > max_scroll)
    s->edit->script_scroll_line = max_scroll;
  if (s->edit->script_scroll_line < 0)
    s->edit->script_scroll_line = 0;

  const float gutter_w = 50.0f;
  const float code_x = vp.x + gutter_w + 8.0f;
  const float code_right = vp.x + vp.width - 10.0f;
  studio_ui_box(s, studio_ui_area(vp.x, top_y, gutter_w, code_h), th->panel);
  studio_ui_box(s, studio_ui_area(vp.x + gutter_w, top_y, 1.0f, code_h),
                th->separator);

  char line_buf[MT_SCRIPT_LINE_MAX_LEN];
  for (int i = 0; i < vis_lines; ++i) {
    const int li = s->edit->script_scroll_line + i;
    if (li >= total_lines)
      break;
    const uint32_t line_no = (uint32_t)(li + 1);
    const float ry = top_y + (float)i * row_h;
    const float mid_y = ry + row_h * 0.5f;

    const bool has_bp = mt_script_session_has_bp(sess, line_no);
    const bool is_active =
        (sess->debugging || sess->last_faulted) && sess->active_line == line_no;
    const bool is_err = !sess->compile_ok && sess->last_err.line == line_no;
    const bool is_caret = cpos.line == line_no;

    if (is_active)
      studio_ui_box(s,
                    studio_ui_area(vp.x + gutter_w + 1.0f, ry,
                                   vp.width - gutter_w - 1.0f, row_h),
                    sess->last_faulted ? th->stop_tint : th->play_tint);
    else if (is_err)
      studio_ui_box(s,
                    studio_ui_area(vp.x + gutter_w + 1.0f, ry,
                                   vp.width - gutter_w - 1.0f, row_h),
                    th->stop_tint);
    else if (is_caret)
      studio_ui_box(s,
                    studio_ui_area(vp.x + gutter_w + 1.0f, ry,
                                   vp.width - gutter_w - 1.0f, row_h),
                    th->surface);

    const MtRect bp_r = studio_ui_area(vp.x, ry, gutter_w, row_h);
    (void)studio_ui_hot(s, bp_r, SCRIPT_BP_TOGGLE, (int)line_no);
    if (has_bp) {
      studio_ui_box(s, studio_ui_area(vp.x + 5.0f, ry + 5.0f, 8.0f, 8.0f),
                    th->stop);
    }
    if (is_active) {
      studio_ui_label(s, vp.x + 14.0f, mid_y, 1,
                      sess->last_faulted ? th->stop : th->play, ">", 10.0f);
    } else if (is_err) {
      studio_ui_label(s, vp.x + 12.0f, mid_y, 1, th->stop, "!", 10.0f);
    }
    char lnum[16] = {0};
    SDL_snprintf(lnum, sizeof(lnum), "%u", (unsigned)line_no);
    studio_ui_label_numeric(s, vp.x + gutter_w - 6.0f, mid_y, 0,
                            is_caret ? th->text_primary : th->text_muted, lnum,
                            28.0f);

    const MtRect code_r = studio_ui_area(vp.x + gutter_w + 1.0f, ry,
                                         vp.width - gutter_w - 1.0f, row_h);
    (void)studio_ui_hot(s, code_r, SCRIPT_LINE_CLICK, (int)line_no);

    size_t line_len = 0U;
    if (mt_script_doc_line_text(doc, (MtScriptLineRead){
                                         .line_idx = (size_t)li,
                                         .out_buf = line_buf,
                                         .cap = sizeof(line_buf),
                                         .out_len = &line_len,
                                     }) == MT_SUCCESS) {
      script_draw_line_tokens(s,
                              (ScriptLineLayout){.x_start = code_x,
                                                 .mid_y = mid_y,
                                                 .clip_right = code_right},
                              line_buf, line_len);
      if (is_caret && s->edit->script_focus_input == 0) {
        const char *p = line_buf;
        uint32_t col_i = 1U;
        while (*p != '\0' && col_i < cpos.column) {
          (void)SDL_StepUTF8(&p, NULL);
          ++col_i;
        }
        const size_t prefix_len = (size_t)(p - line_buf);
        char prefix[MT_SCRIPT_LINE_MAX_LEN];
        const size_t plen =
            prefix_len < sizeof(prefix) - 1U ? prefix_len : sizeof(prefix) - 1U;
        for (size_t k = 0U; k < plen; ++k)
          prefix[k] = line_buf[k];
        prefix[plen] = '\0';
        const float cx = code_x + studio_ui_text_width(s, 0, prefix);
        if (cx < code_right)
          studio_ui_box(s, studio_ui_area(cx, ry + 2.0f, 2.0f, row_h - 4.0f),
                        th->focus);
      }
    }
  }

  /* Live Debugger Pane (Output + Call Stack + Locals). */
  const float dbg_y = top_y + code_h;
  studio_ui_box(s, studio_ui_area(vp.x, dbg_y, vp.width, dbg_h), th->panel);
  studio_ui_box(s, studio_ui_area(vp.x, dbg_y, vp.width, 1.0f), th->separator);

  const float half_w = floorf((vp.width - 24.0f) * 0.5f);
  studio_ui_label_ui(s, vp.x + 10.0f, dbg_y + 12.0f, 1, th->text_primary,
                     "Call Stack", 92.0f);
  studio_ui_label_ui(s, vp.x + 16.0f + half_w, dbg_y + 12.0f, 1,
                     th->text_primary, "Locals", 72.0f);

  if (sess->stack_count == 0U) {
    studio_ui_label(s, vp.x + 10.0f, dbg_y + 32.0f, 0, th->text_muted,
                    sess->debugging ? "No active frames."
                                    : "Click Dbg or set BP (F9).",
                    half_w);
  } else {
    const size_t max_f = sess->stack_count < 3U ? sess->stack_count : 3U;
    for (size_t f = 0U; f < max_f; ++f) {
      const MtVm2StackFrame fr = sess->stack[f];
      const MtRect fr_r = studio_ui_area(
          vp.x + 8.0f, dbg_y + 22.0f + (float)f * 19.0f, half_w, 18.0f);
      const bool sel = (uint8_t)f == s->edit->script_selected_frame;
      (void)studio_ui_hot(s, fr_r, SCRIPT_STACK_SELECT, (int)f);
      if (sel)
        studio_ui_box(s, fr_r, th->focus_tint);
      char fbuf[96] = {0};
      SDL_snprintf(fbuf, sizeof(fbuf), "%s%s  L%u", sel ? "> " : "", fr.name,
                   (unsigned)fr.line);
      studio_ui_label(s, fr_r.x + 4.0f, fr_r.y + 9.0f, sel ? 1 : 0,
                      sel ? th->text_primary : th->text_secondary, fbuf,
                      fr_r.width - 8.0f);
    }
  }

  MtVm2VarWatch watches[16];
  size_t nw = 0U;
  if (sess->debugging || sess->last_faulted) {
    nw = mt_vm2_debug_locals(&sess->vm, &sess->program,
                             s->edit->script_selected_frame, watches, 16U);
  }
  if (nw == 0U) {
    studio_ui_label(s, vp.x + 16.0f + half_w, dbg_y + 32.0f, 0, th->text_muted,
                    "No locals in frame.", half_w);
  } else {
    const size_t max_w = nw < 3U ? nw : 3U;
    for (size_t w = 0U; w < max_w; ++w) {
      char wbuf[96] = {0};
      SDL_snprintf(wbuf, sizeof(wbuf), "%s = %lld", watches[w].name,
                   (long long)watches[w].value);
      studio_ui_label(s, vp.x + 16.0f + half_w,
                      dbg_y + 31.0f + (float)w * 19.0f, 0, th->text_primary,
                      wbuf, half_w);
    }
  }

  const float out_y = dbg_y + dbg_h - 14.0f;
  studio_ui_box(s, studio_ui_area(vp.x, dbg_y + dbg_h - 26.0f, vp.width, 1.0f),
                th->separator);
  const char *out_txt =
      s->edit->script_output[0] != '\0'
          ? s->edit->script_output
          : "Ready. F5 Run · F9 Breakpoint · F10 Over · F11 Into";
  studio_ui_label(
      s, vp.x + 10.0f, out_y, 0,
      (!sess->compile_ok || sess->last_faulted) ? th->stop : th->text_secondary,
      out_txt, fmaxf(40.0f, vp.width - 20.0f));
  s->edit->script_drawn = true;
}

bool studio_script_activate(Studio *s, Hit h) {
  if (!s || !s->edit)
    return false;
  switch (h.action) {
  case SCRIPT_OPEN:
    studio_script_open(s);
    return true;
  case SCRIPT_CLOSE:
    studio_script_close(s);
    return true;
  case SCRIPT_SAVE:
    (void)script_save_current(s);
    return true;
  case SCRIPT_RUN:
    script_run_now(s);
    return true;
  case SCRIPT_DEBUG:
    script_debug_continue(s);
    return true;
  case SCRIPT_DEBUG_STOP:
    mt_script_session_debug_stop(&s->edit->script_sess);
    SDL_strlcpy(s->edit->script_output, "Debugger stopped.",
                sizeof(s->edit->script_output));
    return true;
  case SCRIPT_STEP_OVER:
    script_do_step(s, MT_VM2_STEP_OVER);
    return true;
  case SCRIPT_STEP_INTO:
    script_do_step(s, MT_VM2_STEP_INTO);
    return true;
  case SCRIPT_STEP_OUT:
    script_do_step(s, MT_VM2_STEP_OUT);
    return true;
  case SCRIPT_BP_TOGGLE: {
    bool enabled = false;
    if (h.index > 0 &&
        mt_script_session_toggle_bp(&s->edit->script_sess, (uint32_t)h.index,
                                    &enabled) == MT_SUCCESS) {
      char msg[64] = {0};
      SDL_snprintf(msg, sizeof(msg), "Breakpoint %s on line %d.",
                   enabled ? "set" : "cleared", h.index);
      studio_status(s, msg);
    }
    return true;
  }
  case SCRIPT_UNDO: {
    bool applied = false;
    (void)mt_script_doc_undo(&s->edit->script_doc, &applied);
    if (applied)
      recompile_now(s);
    return true;
  }
  case SCRIPT_REDO: {
    bool applied = false;
    (void)mt_script_doc_redo(&s->edit->script_doc, &applied);
    if (applied)
      recompile_now(s);
    return true;
  }
  case SCRIPT_FIND_TOGGLE:
    s->edit->script_find_open = !s->edit->script_find_open;
    s->edit->script_focus_input = s->edit->script_find_open ? 1 : 0;
    return true;
  case SCRIPT_FIND_NEXT: {
    if (s->edit->script_find_buf[0] == '\0')
      return true;
    s->edit->script_last_match_count = (int)mt_script_doc_find_count(
        &s->edit->script_doc, s->edit->script_find_buf, false);
    MtScriptMatch m = {0};
    if (mt_script_doc_find_next(
            &s->edit->script_doc,
            (MtScriptFindSpec){
                .query = s->edit->script_find_buf,
                .from_byte = s->edit->script_doc.cursor_byte + 1U,
                .case_sensitive = false,
            },
            &m) == MT_SUCCESS &&
        m.found) {
      (void)mt_script_doc_set_cursor_line_col(
          &s->edit->script_doc,
          (MtScriptLineCol){.line = m.line, .col = m.column});
      ensure_line_visible(s, m.line);
    }
    return true;
  }
  case SCRIPT_REPLACE_ONE:
    if (s->edit->script_find_buf[0] != '\0') {
      MtScriptMatch m = {0};
      if (mt_script_doc_replace_one(
              &s->edit->script_doc,
              (MtScriptReplaceSpec){
                  .query = s->edit->script_find_buf,
                  .replacement = s->edit->script_replace_buf,
                  .from_byte = s->edit->script_doc.cursor_byte,
                  .case_sensitive = false,
              },
              &m) == MT_SUCCESS) {
        recompile_now(s);
      }
      s->edit->script_last_match_count = (int)mt_script_doc_find_count(
          &s->edit->script_doc, s->edit->script_find_buf, false);
    }
    return true;
  case SCRIPT_REPLACE_ALL:
    if (s->edit->script_find_buf[0] != '\0') {
      size_t count = 0U;
      if (mt_script_doc_replace_all(
              &s->edit->script_doc,
              (MtScriptReplaceSpec){
                  .query = s->edit->script_find_buf,
                  .replacement = s->edit->script_replace_buf,
                  .case_sensitive = false,
              },
              &count) == MT_SUCCESS) {
        SDL_snprintf(s->edit->script_output, sizeof(s->edit->script_output),
                     "Replaced %zu occurrence(s).", count);
        recompile_now(s);
      }
      s->edit->script_last_match_count = 0;
    }
    return true;
  case SCRIPT_LINE_CLICK:
    s->edit->script_focus_input = 0;
    if (h.index > 0) {
      (void)mt_script_doc_set_cursor_line_col(
          &s->edit->script_doc,
          (MtScriptLineCol){.line = (uint32_t)h.index, .col = 1U});
    }
    return true;
  case SCRIPT_STACK_SELECT:
    if (h.index >= 0 && (size_t)h.index < s->edit->script_sess.stack_count) {
      s->edit->script_selected_frame = (uint8_t)h.index;
      ensure_line_visible(s, s->edit->script_sess.stack[h.index].line);
    }
    return true;
  default:
    return false;
  }
}

static void pop_utf8_char(char *buf) {
  size_t n = SDL_strlen(buf);
  if (n == 0U)
    return;
  do {
    --n;
  } while (n > 0U && ((unsigned char)buf[n] & 0xC0U) == 0x80U);
  buf[n] = '\0';
}

bool studio_script_key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  if (!s || !s->edit || !s->script_open)
    return false;
  if (code == SDLK_ESCAPE) {
    if (s->edit->script_find_open) {
      s->edit->script_find_open = false;
      s->edit->script_focus_input = 0;
      return true;
    }
    studio_script_close(s);
    return true;
  }
  if (code == SDLK_S && (mod & SDL_KMOD_CTRL) && !(mod & SDL_KMOD_SHIFT)) {
    (void)script_save_current(s);
    return true;
  }
  if (code == SDLK_Z && (mod & SDL_KMOD_CTRL)) {
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_UNDO});
    return true;
  }
  if (code == SDLK_Y && (mod & SDL_KMOD_CTRL)) {
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_REDO});
    return true;
  }
  if (code == SDLK_F && (mod & SDL_KMOD_CTRL)) {
    s->edit->script_find_open = true;
    s->edit->script_focus_input = 1;
    return true;
  }
  if (code == SDLK_H && (mod & SDL_KMOD_CTRL)) {
    s->edit->script_find_open = true;
    s->edit->script_focus_input = 2;
    return true;
  }
  if (code == SDLK_F5) {
    script_run_now(s);
    return true;
  }
  if (code == SDLK_F9) {
    MtScriptPos pos = {0};
    if (mt_script_doc_cursor_pos(&s->edit->script_doc, &pos) == MT_SUCCESS)
      (void)studio_script_activate(
          s, (Hit){.action = SCRIPT_BP_TOGGLE, .index = (int)pos.line});
    return true;
  }
  if (code == SDLK_F10) {
    script_do_step(s, MT_VM2_STEP_OVER);
    return true;
  }
  if (code == SDLK_F11) {
    script_do_step(s,
                   (mod & SDL_KMOD_SHIFT) ? MT_VM2_STEP_OUT : MT_VM2_STEP_INTO);
    return true;
  }

  if (s->edit->script_find_open && s->edit->script_focus_input > 0) {
    char *buf = s->edit->script_focus_input == 1 ? s->edit->script_find_buf
                                                 : s->edit->script_replace_buf;
    if (code == SDLK_TAB) {
      s->edit->script_focus_input = s->edit->script_focus_input == 1 ? 2 : 0;
    } else if (code == SDLK_BACKSPACE) {
      pop_utf8_char(buf);
    } else if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      (void)studio_script_activate(
          s, (Hit){.action = s->edit->script_focus_input == 1
                                 ? SCRIPT_FIND_NEXT
                                 : SCRIPT_REPLACE_ONE});
    }
    return true;
  }

  MtScriptDoc *doc = &s->edit->script_doc;
  switch (code) {
  case SDLK_LEFT:
    mt_script_doc_move_cursor(doc, MT_CUR_LEFT);
    return true;
  case SDLK_RIGHT:
    mt_script_doc_move_cursor(doc, MT_CUR_RIGHT);
    return true;
  case SDLK_UP:
    mt_script_doc_move_cursor(doc, MT_CUR_UP);
    return true;
  case SDLK_DOWN:
    mt_script_doc_move_cursor(doc, MT_CUR_DOWN);
    return true;
  case SDLK_HOME:
    mt_script_doc_move_cursor(doc, MT_CUR_HOME);
    return true;
  case SDLK_END:
    mt_script_doc_move_cursor(doc, MT_CUR_END);
    return true;
  case SDLK_BACKSPACE:
    if (mt_script_doc_backspace(doc) == MT_SUCCESS)
      recompile_now(s);
    return true;
  case SDLK_DELETE:
    if (mt_script_doc_delete_forward(doc) == MT_SUCCESS)
      recompile_now(s);
    return true;
  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    if (mt_script_doc_insert(doc, (MtScriptInsertSpec){
                                      .byte_pos = doc->cursor_byte,
                                      .text = "\n",
                                      .byte_len = 1U,
                                  }) == MT_SUCCESS)
      recompile_now(s);
    return true;
  case SDLK_TAB:
    if (mt_script_doc_insert(doc, (MtScriptInsertSpec){
                                      .byte_pos = doc->cursor_byte,
                                      .text = "  ",
                                      .byte_len = 2U,
                                  }) == MT_SUCCESS)
      recompile_now(s);
    return true;
  default:
    return true;
  }
}

void studio_script_text_input(Studio *s, const char *text) {
  if (!s || !s->edit || !s->script_open || !text || text[0] == '\0')
    return;
  if (s->edit->script_find_open && s->edit->script_focus_input > 0) {
    char *buf = s->edit->script_focus_input == 1 ? s->edit->script_find_buf
                                                 : s->edit->script_replace_buf;
    if (SDL_strlen(buf) + SDL_strlen(text) < (size_t)MT_SCRIPT_QUERY_MAX)
      SDL_strlcat(buf, text, (size_t)MT_SCRIPT_QUERY_MAX);
    return;
  }
  if (mt_script_doc_insert(&s->edit->script_doc,
                           (MtScriptInsertSpec){
                               .byte_pos = s->edit->script_doc.cursor_byte,
                               .text = text,
                               .byte_len = SDL_strlen(text),
                           }) == MT_SUCCESS) {
    recompile_now(s);
  }
}

void studio_script_wheel(Studio *s, int dir) {
  if (!s || !s->edit || !s->script_open)
    return;
  s->edit->script_scroll_line += dir * 2;
  if (s->edit->script_scroll_line < 0)
    s->edit->script_scroll_line = 0;
}
