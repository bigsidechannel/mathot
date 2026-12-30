#ifndef MATHOT_EDITOR_SCRIPT_H
#define MATHOT_EDITOR_SCRIPT_H

#include <mathot/log.h>
#include <mathot/script_vm.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_script.h
 * @brief Headless Piece-Table Mathot Script 2.0 document editor, syntax
 * tokenizer, incremental compiler, and debugger session API.
 */

/** @brief Capacity limits for the headless script editor and debugger. */
enum : uint32_t {
  MT_SCRIPT_DOC_MAX_BYTES = 262144U, /**< Max script buffer size (256 KiB). */
  MT_SCRIPT_UNDO_MAX = 128U,         /**< Max undo/redo history entries. */
  MT_SCRIPT_LINE_MAX_LEN = 1024U, /**< Max bytes per single displayed line. */
  MT_SCRIPT_SPANS_MAX = 128U,     /**< Max syntax spans returned per line. */
  MT_SCRIPT_QUERY_MAX = 128U,     /**< Max find/replace query bytes. */
  MT_SCRIPT_PATH_MAX = 512U       /**< Max UTF-8 script path bytes. */
};

/** @brief Backing buffer selector for a single piece-table segment. */
typedef enum {
  MT_PIECE_ORIG = 0, /**< Immutable original loaded text buffer. */
  MT_PIECE_ADD = 1   /**< Append-only inserted text buffer. */
} MtPieceSource;

/** @brief Single contiguous text span in the piece table. */
typedef struct {
  MtPieceSource source; /**< Backing buffer identifier. */
  size_t offset;        /**< Starting byte offset inside source buffer. */
  size_t length;        /**< Segment length in bytes. */
} MtPiece;

/** @brief Piece-table snapshot stored inside the undo/redo stack. */
typedef struct {
  MtPiece *pieces;    /**< Cloned piece array for this history entry. */
  size_t piece_count; /**< Number of pieces in snapshot. */
  size_t total_bytes; /**< Document byte length at snapshot time. */
  size_t cursor_byte; /**< Cursor byte offset at snapshot time. */
} MtScriptUndoEntry;

/** @brief UTF-8 Piece-Table document with cached line offsets and undo stack.
 */
typedef struct {
  char *orig_buf;      /**< Immutable initial text buffer. */
  size_t orig_len;     /**< Byte length of orig_buf. */
  char *add_buf;       /**< Append-only edits buffer. */
  size_t add_len;      /**< Used bytes in add_buf. */
  size_t add_cap;      /**< Allocated bytes in add_buf. */
  MtPiece *pieces;     /**< Active piece sequence. */
  size_t piece_count;  /**< Number of active pieces. */
  size_t piece_cap;    /**< Allocated piece slots. */
  size_t total_bytes;  /**< Total UTF-8 document bytes. */
  size_t cursor_byte;  /**< Caret byte position on UTF-8 boundary. */
  size_t *line_starts; /**< Cached starting byte offset of each line. */
  size_t line_count;   /**< Cached number of lines (always >= 1). */
  size_t line_cap;     /**< Allocated slots in line_starts. */
  uint64_t revision;   /**< Monotonic edit counter. */
  uint64_t saved_rev;  /**< Revision matching last load or save. */
  char path[MT_SCRIPT_PATH_MAX]; /**< Associated UTF-8 file path. */
  MtScriptUndoEntry *undo_stack; /**< Heap-allocated undo snapshot ring. */
  size_t undo_count;             /**< Valid snapshots in undo_stack. */
  size_t undo_cursor;            /**< Active cursor in undo_stack. */
} MtScriptDoc;

/** @brief Parameters for inserting UTF-8 text into MtScriptDoc. */
typedef struct {
  size_t byte_pos;  /**< Insertion offset on a UTF-8 boundary. */
  const char *text; /**< UTF-8 text to insert (no NUL bytes). */
  size_t byte_len;  /**< Byte count of text. */
} MtScriptInsertSpec;

/** @brief Parameters for deleting a UTF-8 byte range from MtScriptDoc. */
typedef struct {
  size_t byte_pos; /**< Start offset on a UTF-8 boundary. */
  size_t byte_len; /**< Bytes to remove (ends on a UTF-8 boundary). */
} MtScriptDeleteSpec;

/** @brief Cursor movement directions for UTF-8 navigation. */
typedef enum {
  MT_CUR_LEFT = 0,  /**< Move one UTF-8 codepoint backward. */
  MT_CUR_RIGHT = 1, /**< Move one UTF-8 codepoint forward. */
  MT_CUR_UP = 2,    /**< Move to previous line preserving column. */
  MT_CUR_DOWN = 3,  /**< Move to next line preserving column. */
  MT_CUR_HOME = 4,  /**< Move to start of current line. */
  MT_CUR_END = 5    /**< Move to end of current line. */
} MtScriptCursorDir;

/** @brief Cursor coordinates reported in 1-based line/column and bytes. */
typedef struct {
  uint32_t line;      /**< 1-based line index. */
  uint32_t column;    /**< 1-based UTF-8 codepoint column. */
  size_t byte_offset; /**< Byte offset inside the document. */
} MtScriptPos;

/** @brief Target 1-based line and UTF-8 column for cursor placement. */
typedef struct {
  uint32_t line; /**< 1-based target line (clamped to document bounds). */
  uint32_t col;  /**< 1-based target UTF-8 column (clamped to line). */
} MtScriptLineCol;

/** @brief Output buffer specification for reading one line without malloc. */
typedef struct {
  size_t line_idx; /**< 0-based line index to read. */
  char *out_buf;   /**< Destination buffer (NUL-terminated on success). */
  size_t cap;      /**< Capacity of out_buf in bytes. */
  size_t *out_len; /**< Optional bytes written excluding NUL. */
} MtScriptLineRead;

/** @brief Output buffer specification for materializing full text. */
typedef struct {
  char *out_buf;   /**< Destination buffer (NUL-terminated on success). */
  size_t cap;      /**< Capacity of out_buf in bytes. */
  size_t *out_len; /**< Optional bytes written excluding NUL. */
} MtScriptMaterializeSpec;

/** @brief Search query parameters for mt_script_doc_find_next. */
typedef struct {
  const char *query;   /**< Non-empty UTF-8 search needle. */
  size_t from_byte;    /**< Starting byte offset (wraps around end). */
  bool case_sensitive; /**< True for exact byte/case matching. */
} MtScriptFindSpec;

/** @brief Match span returned by find/replace operations. */
typedef struct {
  bool found;      /**< True if a match was found. */
  size_t byte_pos; /**< Starting byte offset of match. */
  size_t byte_len; /**< Byte length of match. */
  uint32_t line;   /**< 1-based line number of match. */
  uint32_t column; /**< 1-based UTF-8 column of match. */
} MtScriptMatch;

/** @brief Parameters for replace-one and atomic replace-all operations. */
typedef struct {
  const char *query;       /**< Non-empty search needle. */
  const char *replacement; /**< UTF-8 replacement text (may be empty). */
  size_t from_byte;        /**< Search starting offset for replace-one. */
  bool case_sensitive;     /**< True for case-sensitive search. */
} MtScriptReplaceSpec;

/** @brief Syntax highlight token categories for Mathot Script 2.0. */
typedef enum {
  MT_SYN_PLAIN = 0,    /**< Whitespace or plain punctuation. */
  MT_SYN_KEYWORD = 1,  /**< Language keyword (let, fn, if, yield, ...). */
  MT_SYN_TYPE = 2,     /**< Built-in type (int, bool, fixed, array). */
  MT_SYN_NUMBER = 3,   /**< Integer or fixed-point literal. */
  MT_SYN_STRING = 4,   /**< Double-quoted string literal. */
  MT_SYN_COMMENT = 5,  /**< Line comment (// ...). */
  MT_SYN_OPERATOR = 6, /**< Operators and delimiters. */
  MT_SYN_IDENT = 7     /**< User identifier. */
} MtSyntaxKind;

/** @brief Single byte-range syntax highlight span inside one line. */
typedef struct {
  uint16_t start;    /**< Start byte offset within line. */
  uint16_t length;   /**< Span length in bytes. */
  MtSyntaxKind kind; /**< Syntax highlight category. */
} MtSyntaxSpan;

/** @brief Incremental compiler and live VM 2.0 debugger session state. */
typedef struct {
  MtVm2Program program;    /**< Last successfully compiled bytecode program. */
  bool has_program;        /**< True when program holds valid bytecode. */
  uint64_t compiled_rev;   /**< Document revision matching program/error. */
  bool compile_ok;         /**< True when latest compile succeeded. */
  MtScript2Error last_err; /**< Diagnostic from failed compile or fault. */
  double last_compile_ms;  /**< Duration of last compile attempt (ms). */
  uint32_t breakpoints[MT_VM2_BREAKPOINTS_MAX]; /**< Active 1-based lines. */
  size_t bp_count;      /**< Number of active breakpoints. */
  MtVm2State vm;        /**< Active or last-run VM 2.0 state. */
  bool debugging;       /**< True while paused or stepping in debugger. */
  uint32_t active_line; /**< Paused or faulting 1-based source line. */
  bool last_faulted;    /**< True if last run/step terminated in fault. */
  MtVm2StackFrame stack[MT_VM2_CALL_STACK_MAX + 1U]; /**< Snapshot stack. */
  size_t stack_count;                    /**< Active entries in stack. */
  MtVm2VarWatch locals[MT_VM2_REGS_MAX]; /**< Live locals for top frame. */
  size_t local_count;                    /**< Active entries in locals. */
} MtScriptSession;

/** @brief Initializes an empty UTF-8 Piece-Table script document. */
MtResult mt_script_doc_init(MtScriptDoc *doc);

/** @brief Releases all heap memory owned by a script document. */
void mt_script_doc_free(MtScriptDoc *doc);

/** @brief Replaces document contents with validated UTF-8 text and resets undo.
 */
MtResult mt_script_doc_set_text(MtScriptDoc *doc, const char *text,
                                size_t byte_len);

/** @brief Inserts validated UTF-8 text and records a single undo entry. */
MtResult mt_script_doc_insert(MtScriptDoc *doc, MtScriptInsertSpec spec);

/** @brief Deletes a validated UTF-8 byte range and records an undo entry. */
MtResult mt_script_doc_delete(MtScriptDoc *doc, MtScriptDeleteSpec spec);

/** @brief Deletes one UTF-8 codepoint immediately before the cursor. */
MtResult mt_script_doc_backspace(MtScriptDoc *doc);

/** @brief Deletes one UTF-8 codepoint immediately after the cursor. */
MtResult mt_script_doc_delete_forward(MtScriptDoc *doc);

/** @brief Moves the cursor along UTF-8 codepoint or cached line boundaries. */
void mt_script_doc_move_cursor(MtScriptDoc *doc, MtScriptCursorDir dir);

/** @brief Reports 1-based line, 1-based UTF-8 column, and byte offset. */
MtResult mt_script_doc_cursor_pos(const MtScriptDoc *doc, MtScriptPos *out);

/** @brief Moves the cursor to a clamped 1-based line and UTF-8 column. */
MtResult mt_script_doc_set_cursor_line_col(MtScriptDoc *doc,
                                           MtScriptLineCol target);

/** @brief Reverts the most recent edit snapshot if available. */
MtResult mt_script_doc_undo(MtScriptDoc *doc, bool *out_applied);

/** @brief Reapplies a reverted edit snapshot if available. */
MtResult mt_script_doc_redo(MtScriptDoc *doc, bool *out_applied);

/** @brief Returns the cached number of lines (at least 1 for valid doc). */
size_t mt_script_doc_line_count(const MtScriptDoc *doc);

/** @brief Copies one line without newline characters and with zero heap allocs.
 */
MtResult mt_script_doc_line_text(const MtScriptDoc *doc, MtScriptLineRead spec);

/** @brief Copies full document UTF-8 text into a caller-provided buffer. */
MtResult mt_script_doc_materialize(const MtScriptDoc *doc,
                                   MtScriptMaterializeSpec spec);

/** @brief Returns true when document revision differs from last load/save. */
bool mt_script_doc_is_dirty(const MtScriptDoc *doc);

/** @brief Searches for the next occurrence, wrapping around the document end.
 */
MtResult mt_script_doc_find_next(const MtScriptDoc *doc, MtScriptFindSpec spec,
                                 MtScriptMatch *out);

/** @brief Counts non-overlapping occurrences of query in the document. */
size_t mt_script_doc_find_count(const MtScriptDoc *doc, const char *query,
                                bool case_sensitive);

/** @brief Replaces the next occurrence starting from spec.from_byte. */
MtResult mt_script_doc_replace_one(MtScriptDoc *doc, MtScriptReplaceSpec spec,
                                   MtScriptMatch *out);

/** @brief Atomically replaces all occurrences as a single undo transaction. */
MtResult mt_script_doc_replace_all(MtScriptDoc *doc, MtScriptReplaceSpec spec,
                                   size_t *out_count);

/** @brief Safely reads a regular UTF-8 script file into doc. */
MtResult mt_script_doc_load_file(MtScriptDoc *doc, const char *path);

/** @brief Atomically writes doc to path using a fresh sibling .tmp file. */
MtResult mt_script_doc_save_file(MtScriptDoc *doc, const char *path);

/** @brief Tokenizes one Mathot Script 2.0 line with zero heap allocations. */
size_t mt_script_tokenize_line(const char *line, size_t line_len,
                               MtSyntaxSpan *out_spans, size_t max_spans);

/** @brief Initializes an incremental script compile/debug session. */
void mt_script_session_init(MtScriptSession *sess);

/** @brief Clears a script compile/debug session back to initial state. */
void mt_script_session_free(MtScriptSession *sess);

/** @brief Recompiles doc only when revision changed since compiled_rev. */
MtResult mt_script_session_compile_if_dirty(MtScriptSession *sess,
                                            const MtScriptDoc *doc,
                                            const MtVm2Context *ctx,
                                            bool *out_recompiled);

/** @brief Toggles a 1-based source line breakpoint in the session. */
MtResult mt_script_session_toggle_bp(MtScriptSession *sess, uint32_t line,
                                     bool *out_enabled);

/** @brief Returns true if the given 1-based source line has a breakpoint. */
bool mt_script_session_has_bp(const MtScriptSession *sess, uint32_t line);

/** @brief Removes all active breakpoints from the session. */
void mt_script_session_clear_bps(MtScriptSession *sess);

/** @brief Compiles if needed and runs the program to completion or fault. */
MtResult mt_script_session_run(MtScriptSession *sess, const MtScriptDoc *doc,
                               const MtVm2Context *ctx, MtVm2Sandbox sandbox);

/** @brief Compiles if needed and starts debugging paused at first line or BP.
 */
MtResult mt_script_session_debug_start(MtScriptSession *sess,
                                       const MtScriptDoc *doc,
                                       const MtVm2Context *ctx,
                                       MtVm2Sandbox sandbox);

/** @brief Advances an active debug session and refreshes stack/locals watch. */
MtResult mt_script_session_debug_step(MtScriptSession *sess,
                                      const MtVm2Context *ctx,
                                      MtVm2StepMode mode);

/** @brief Stops an active debugging session while keeping compiled bytecode. */
void mt_script_session_debug_stop(MtScriptSession *sess);

#endif
