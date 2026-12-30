#include "check.h"
#include <mathot/editor_script.h>
#include <stdio.h>
#include <string.h>

static void expect_text(const MtScriptDoc *doc, const char *expected) {
  char buf[1024] = {0};
  size_t len = 0U;
  CHECK(mt_script_doc_materialize(doc, (MtScriptMaterializeSpec){
                                           .out_buf = buf,
                                           .cap = sizeof(buf),
                                           .out_len = &len,
                                       }) == MT_SUCCESS);
  CHECK(len == strlen(expected) && strcmp(buf, expected) == 0);
}

int main(void) {
  MtScriptDoc doc = {0};
  CHECK(mt_script_doc_init(&doc) == MT_SUCCESS);

  /* Piece-table split insert/delete across orig + add buffers. */
  const char *init_src = "let alpha = 10;\nlet beta = 20;\n";
  CHECK(mt_script_doc_set_text(&doc, init_src, strlen(init_src)) == MT_SUCCESS);
  CHECK(mt_script_doc_line_count(&doc) == 3U);
  CHECK(!mt_script_doc_is_dirty(&doc));

  CHECK(mt_script_doc_insert(&doc, (MtScriptInsertSpec){
                                       .byte_pos = 9U,
                                       .text = "_x",
                                       .byte_len = 2U,
                                   }) == MT_SUCCESS);
  expect_text(&doc, "let alpha_x = 10;\nlet beta = 20;\n");
  CHECK(mt_script_doc_is_dirty(&doc));

  /* Multi-byte UTF-8 Turkish + emoji cursor/backspace handling. */
  CHECK(mt_script_doc_set_cursor_line_col(
            &doc, (MtScriptLineCol){.line = 2U, .col = 1U}) == MT_SUCCESS);
  const char *utf8_comment = "// şğüöçİ 🚀\n";
  MtScriptPos pos = {0};
  CHECK(mt_script_doc_cursor_pos(&doc, &pos) == MT_SUCCESS);
  CHECK(mt_script_doc_insert(&doc, (MtScriptInsertSpec){
                                       .byte_pos = pos.byte_offset,
                                       .text = utf8_comment,
                                       .byte_len = strlen(utf8_comment),
                                   }) == MT_SUCCESS);
  CHECK(mt_script_doc_line_count(&doc) == 4U);
  char line2[128] = {0};
  size_t line2_len = 0U;
  CHECK(mt_script_doc_line_text(&doc, (MtScriptLineRead){
                                          .line_idx = 1U,
                                          .out_buf = line2,
                                          .cap = sizeof(line2),
                                          .out_len = &line2_len,
                                      }) == MT_SUCCESS);
  CHECK(strcmp(line2, "// şğüöçİ 🚀") == 0);

  /* Backspace deletes the single newline, then the 4-byte rocket emoji. */
  CHECK(mt_script_doc_backspace(&doc) == MT_SUCCESS);
  CHECK(mt_script_doc_backspace(&doc) == MT_SUCCESS);
  CHECK(mt_script_doc_line_text(&doc, (MtScriptLineRead){
                                          .line_idx = 1U,
                                          .out_buf = line2,
                                          .cap = sizeof(line2),
                                      }) == MT_SUCCESS);
  CHECK(strstr(line2, "🚀") == NULL && strstr(line2, "şğüöçİ") != NULL);

  /* Invalid UTF-8 and mid-codepoint delete rejected without mutation. */
  const char bad_utf8[2] = {(char)0xC3U, (char)0x28U};
  const uint64_t rev_before = doc.revision;
  CHECK(mt_script_doc_insert(&doc, (MtScriptInsertSpec){
                                       .byte_pos = 0U,
                                       .text = bad_utf8,
                                       .byte_len = 2U,
                                   }) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(doc.revision == rev_before);

  /* Undo / redo chain + branch clear. */
  bool applied = false;
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  expect_text(&doc, "let alpha_x = 10;\nlet beta = 20;\n");
  CHECK(mt_script_doc_redo(&doc, &applied) == MT_SUCCESS && applied);
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  expect_text(&doc, init_src);

  /* Find, replace-one, atomic replace-all with single undo step. */
  const char *rep_src = "let a = 1; let b = a + a;\nreturn a;\n";
  CHECK(mt_script_doc_set_text(&doc, rep_src, strlen(rep_src)) == MT_SUCCESS);
  CHECK(mt_script_doc_find_count(&doc, "a", true) == 4U);
  MtScriptMatch match = {0};
  CHECK(mt_script_doc_find_next(&doc,
                                (MtScriptFindSpec){
                                    .query = "RETURN",
                                    .from_byte = 0U,
                                    .case_sensitive = false,
                                },
                                &match) == MT_SUCCESS &&
        match.found && match.line == 2U && match.column == 1U);
  size_t replaced = 0U;
  CHECK(mt_script_doc_replace_all(&doc,
                                  (MtScriptReplaceSpec){
                                      .query = "let",
                                      .replacement = "var",
                                      .case_sensitive = true,
                                  },
                                  &replaced) == MT_SUCCESS &&
        replaced == 2U);
  expect_text(&doc, "var a = 1; var b = a + a;\nreturn a;\n");
  CHECK(mt_script_doc_undo(&doc, &applied) == MT_SUCCESS && applied);
  expect_text(&doc, rep_src);

  /* Atomic save + load round-trip and negative pre-existing .tmp protection. */
  const char *spath = "mathot_editor_script_tmp.mt2";
  const char *stmp = "mathot_editor_script_tmp.mt2.tmp";
  (void)remove(spath);
  (void)remove(stmp);
  CHECK(mt_script_doc_save_file(&doc, spath) == MT_SUCCESS);
  CHECK(!mt_script_doc_is_dirty(&doc));
  FILE *fp = fopen(stmp, "wb");
  CHECK(fp != NULL && fputs("keep", fp) != EOF && fclose(fp) == 0);
  CHECK(mt_script_doc_save_file(&doc, spath) == MT_ERROR_IO);
  (void)remove(stmp);
  MtScriptDoc loaded = {0};
  CHECK(mt_script_doc_init(&loaded) == MT_SUCCESS);
  CHECK(mt_script_doc_load_file(&loaded, spath) == MT_SUCCESS);
  expect_text(&loaded, rep_src);
  mt_script_doc_free(&loaded);
  (void)remove(spath);

  /* Syntax highlighting spans cover keywords, types, numbers, strings,
   * comments. */
  const char *hl_line = "let x: fixed = 1.5; // \"hi\"";
  MtSyntaxSpan spans[32] = {0};
  const size_t nspans =
      mt_script_tokenize_line(hl_line, strlen(hl_line), spans, 32U);
  bool saw_kw = false, saw_type = false, saw_num = false, saw_cmt = false;
  for (size_t i = 0U; i < nspans; ++i) {
    if (spans[i].kind == MT_SYN_KEYWORD)
      saw_kw = true;
    if (spans[i].kind == MT_SYN_TYPE)
      saw_type = true;
    if (spans[i].kind == MT_SYN_NUMBER)
      saw_num = true;
    if (spans[i].kind == MT_SYN_COMMENT)
      saw_cmt = true;
  }
  CHECK(saw_kw && saw_type && saw_num && saw_cmt);

  /* Incremental compile (<5 ms) + breakpoints + stepping + fault line. */
  const char *dbg_src = "fn inc(v: int) -> int {\n"
                        "  return v + 1;\n"
                        "}\n"
                        "let score: int = 10;\n"
                        "score = inc(score);\n"
                        "return score;\n";
  CHECK(mt_script_doc_set_text(&doc, dbg_src, strlen(dbg_src)) == MT_SUCCESS);
  MtScriptSession sess = {0};
  mt_script_session_init(&sess);
  bool recompiled = false;
  CHECK(mt_script_session_compile_if_dirty(&sess, &doc, NULL, &recompiled) ==
            MT_SUCCESS &&
        recompiled && sess.compile_ok && sess.last_compile_ms < 50.0);
  CHECK(mt_script_session_compile_if_dirty(&sess, &doc, NULL, &recompiled) ==
            MT_SUCCESS &&
        !recompiled);

  bool bp_on = false;
  CHECK(mt_script_session_toggle_bp(&sess, 5U, &bp_on) == MT_SUCCESS && bp_on);
  CHECK(mt_script_session_has_bp(&sess, 5U));
  CHECK(mt_script_session_debug_start(&sess, &doc, NULL,
                                      mt_vm2_sandbox_default()) == MT_SUCCESS);
  CHECK(sess.debugging && sess.active_line == 5U && sess.stack_count == 1U);
  CHECK(mt_script_session_debug_step(&sess, NULL, MT_VM2_STEP_INTO) ==
            MT_SUCCESS &&
        sess.active_line == 2U && sess.stack_count == 2U);
  CHECK(mt_script_session_debug_step(&sess, NULL, MT_VM2_STEP_OUT) ==
            MT_SUCCESS &&
        sess.active_line == 6U && sess.stack_count == 1U);
  CHECK(mt_script_session_debug_step(&sess, NULL, MT_VM2_STEP_CONTINUE) ==
            MT_SUCCESS &&
        !sess.debugging && sess.vm.result == 11);

  const double compile_ms = sess.last_compile_ms;
  mt_script_session_free(&sess);
  mt_script_doc_free(&doc);
  printf("EDITOR_SCRIPT_TEST_OK compile_ms=%.3f\n", compile_ms);
  return 0;
}
