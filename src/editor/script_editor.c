#ifndef _WIN32
// NOLINTNEXTLINE(bugprone-reserved-identifier)
#define _POSIX_C_SOURCE 200809L
#endif
#include <mathot/editor_script.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t sd_now_ns(void) {
  struct timespec ts = {0};
  (void)timespec_get(&ts, TIME_UTC);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <io.h>
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

enum : size_t {
  SD_INIT_ADD_CAP = 1024U,
  SD_INIT_PIECE_CAP = 32U,
  SD_INIT_LINE_CAP = 64U
};

typedef struct {
  char *dst;
  const char *src;
  size_t len;
} SdCopyBytes;

typedef struct {
  const char *text;
  size_t len;
} SdTextSlice;

typedef struct {
  const char *buf;
  size_t buf_len;
  size_t pos;
} SdPosCtx;

typedef struct {
  const char *hay;
  size_t hay_len;
  const char *needle;
  size_t needle_len;
  bool case_sensitive;
} SdSearchBuf;

static void copy_bytes(SdCopyBytes op) {
  for (size_t i = 0U; i < op.len; ++i)
    op.dst[i] = op.src[i];
}

static void copy_path(char dst[MT_SCRIPT_PATH_MAX], const char *src) {
  size_t i = 0U;
  while (i + 1U < MT_SCRIPT_PATH_MAX && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static void copy_err_msg(char dst[96], const char *src) {
  size_t i = 0U;
  while (i + 1U < 96U && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static void copy_pieces(MtPiece *dst, const MtPiece *src, size_t count) {
  for (size_t i = 0U; i < count; ++i)
    dst[i] = src[i];
}

static bool doc_valid(const MtScriptDoc *doc) {
  return doc != NULL && doc->pieces != NULL && doc->line_starts != NULL &&
         doc->line_count >= 1U && doc->undo_stack != NULL;
}

static const char *piece_ptr(const MtScriptDoc *doc, MtPiece p) {
  if (p.source == MT_PIECE_ORIG)
    return doc->orig_buf + p.offset;
  return doc->add_buf + p.offset;
}

static bool is_utf8_cont(unsigned char b) { return (b & 0xC0U) == 0x80U; }

static bool validate_utf8(SdTextSlice s) {
  if (s.len == 0U)
    return true;
  if (!s.text)
    return false;
  size_t i = 0U;
  while (i < s.len) {
    const unsigned char b0 = (unsigned char)s.text[i];
    if (b0 == 0U)
      return false;
    if (b0 < 0x80U) {
      i += 1U;
    } else if ((b0 & 0xE0U) == 0xC0U) {
      if (i + 1U >= s.len)
        return false;
      const unsigned char b1 = (unsigned char)s.text[i + 1U];
      if (!is_utf8_cont(b1) || b0 < 0xC2U)
        return false;
      i += 2U;
    } else if ((b0 & 0xF0U) == 0xE0U) {
      if (i + 2U >= s.len)
        return false;
      const unsigned char b1 = (unsigned char)s.text[i + 1U];
      const unsigned char b2 = (unsigned char)s.text[i + 2U];
      if (!is_utf8_cont(b1) || !is_utf8_cont(b2))
        return false;
      if ((b0 == 0xE0U && b1 < 0xA0U) || (b0 == 0xEDU && b1 >= 0xA0U))
        return false;
      i += 3U;
    } else if ((b0 & 0xF8U) == 0xF0U) {
      if (i + 3U >= s.len)
        return false;
      const unsigned char b1 = (unsigned char)s.text[i + 1U];
      const unsigned char b2 = (unsigned char)s.text[i + 2U];
      const unsigned char b3 = (unsigned char)s.text[i + 3U];
      if (!is_utf8_cont(b1) || !is_utf8_cont(b2) || !is_utf8_cont(b3))
        return false;
      if ((b0 == 0xF0U && b1 < 0x90U) || (b0 == 0xF4U && b1 >= 0x90U) ||
          b0 > 0xF4U)
        return false;
      i += 4U;
    } else {
      return false;
    }
  }
  return true;
}

static unsigned char doc_byte_at(const MtScriptDoc *doc, size_t byte_pos) {
  size_t cursor = 0U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    if (byte_pos < cursor + p.length) {
      const char *base = piece_ptr(doc, p);
      return (unsigned char)base[byte_pos - cursor];
    }
    cursor += p.length;
  }
  return 0U;
}

static bool is_utf8_boundary(const MtScriptDoc *doc, size_t byte_pos) {
  if (byte_pos == 0U || byte_pos == doc->total_bytes)
    return true;
  if (byte_pos > doc->total_bytes)
    return false;
  return !is_utf8_cont(doc_byte_at(doc, byte_pos));
}

static bool ensure_add_cap(MtScriptDoc *doc, size_t extra) {
  if (extra > SIZE_MAX - doc->add_len)
    return false;
  const size_t need = doc->add_len + extra;
  if (need <= doc->add_cap)
    return true;
  size_t next = doc->add_cap > 0U ? doc->add_cap : SD_INIT_ADD_CAP;
  while (next < need) {
    if (next > SIZE_MAX / 2U) {
      next = need;
      break;
    }
    next *= 2U;
  }
  char *buf = malloc(next);
  if (!buf)
    return false;
  if (doc->add_buf && doc->add_len > 0U)
    copy_bytes(
        (SdCopyBytes){.dst = buf, .src = doc->add_buf, .len = doc->add_len});
  free(doc->add_buf);
  doc->add_buf = buf;
  doc->add_cap = next;
  return true;
}

static bool ensure_piece_cap(MtScriptDoc *doc, size_t need) {
  if (need <= doc->piece_cap)
    return true;
  size_t next = doc->piece_cap > 0U ? doc->piece_cap : SD_INIT_PIECE_CAP;
  while (next < need) {
    if (next > SIZE_MAX / 2U) {
      next = need;
      break;
    }
    next *= 2U;
  }
  MtPiece *arr = malloc(next * sizeof(MtPiece));
  if (!arr)
    return false;
  if (doc->pieces && doc->piece_count > 0U)
    copy_pieces(arr, doc->pieces, doc->piece_count);
  free(doc->pieces);
  doc->pieces = arr;
  doc->piece_cap = next;
  return true;
}

static bool rebuild_lines(MtScriptDoc *doc) {
  size_t count = 1U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    const char *base = piece_ptr(doc, p);
    for (size_t k = 0U; k < p.length; ++k) {
      if (base[k] == '\n')
        ++count;
    }
  }
  if (count > doc->line_cap) {
    size_t next = doc->line_cap > 0U ? doc->line_cap : SD_INIT_LINE_CAP;
    while (next < count) {
      if (next > SIZE_MAX / 2U) {
        next = count;
        break;
      }
      next *= 2U;
    }
    size_t *arr = malloc(next * sizeof(size_t));
    if (!arr)
      return false;
    free(doc->line_starts);
    doc->line_starts = arr;
    doc->line_cap = next;
  }
  size_t idx = 0U;
  size_t byte_off = 0U;
  doc->line_starts[idx++] = 0U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    const char *base = piece_ptr(doc, p);
    for (size_t k = 0U; k < p.length; ++k) {
      ++byte_off;
      if (base[k] == '\n')
        doc->line_starts[idx++] = byte_off;
    }
  }
  doc->line_count = idx;
  return true;
}

static void free_undo_entry(MtScriptUndoEntry *entry) {
  free(entry->pieces);
  *entry = (MtScriptUndoEntry){0};
}

static void clear_undo(MtScriptDoc *doc) {
  if (!doc->undo_stack)
    return;
  for (size_t i = 0U; i < doc->undo_count; ++i)
    free_undo_entry(&doc->undo_stack[i]);
  doc->undo_count = 0U;
  doc->undo_cursor = 0U;
}

static bool capture_undo_entry(const MtScriptDoc *doc, MtScriptUndoEntry *out) {
  *out = (MtScriptUndoEntry){0};
  if (doc->piece_count > 0U) {
    MtPiece *copy = malloc(doc->piece_count * sizeof(MtPiece));
    if (!copy)
      return false;
    copy_pieces(copy, doc->pieces, doc->piece_count);
    out->pieces = copy;
  }
  out->piece_count = doc->piece_count;
  out->total_bytes = doc->total_bytes;
  out->cursor_byte = doc->cursor_byte;
  return true;
}

static void push_undo_entry(MtScriptDoc *doc, MtScriptUndoEntry snap) {
  for (size_t i = doc->undo_cursor; i < doc->undo_count; ++i)
    free_undo_entry(&doc->undo_stack[i]);
  doc->undo_count = doc->undo_cursor;
  if (doc->undo_count >= (size_t)MT_SCRIPT_UNDO_MAX) {
    free_undo_entry(&doc->undo_stack[0]);
    for (size_t i = 1U; i < doc->undo_count; ++i)
      doc->undo_stack[i - 1U] = doc->undo_stack[i];
    --doc->undo_count;
  }
  doc->undo_stack[doc->undo_count++] = snap;
  doc->undo_cursor = doc->undo_count;
}

static bool restore_undo_entry(MtScriptDoc *doc,
                               const MtScriptUndoEntry *snap) {
  if (snap->piece_count > 0U && !ensure_piece_cap(doc, snap->piece_count))
    return false;
  if (snap->piece_count > 0U)
    copy_pieces(doc->pieces, snap->pieces, snap->piece_count);
  doc->piece_count = snap->piece_count;
  doc->total_bytes = snap->total_bytes;
  doc->cursor_byte = snap->cursor_byte;
  if (doc->cursor_byte > doc->total_bytes)
    doc->cursor_byte = doc->total_bytes;
  return rebuild_lines(doc);
}

static void materialize_into_raw(const MtScriptDoc *doc, char *dst) {
  size_t off = 0U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    const char *src = piece_ptr(doc, p);
    copy_bytes((SdCopyBytes){.dst = dst + off, .src = src, .len = p.length});
    off += p.length;
  }
  dst[off] = '\0';
}

static size_t find_line_idx(const MtScriptDoc *doc, size_t byte_pos) {
  size_t lo = 0U;
  size_t hi = doc->line_count;
  while (lo + 1U < hi) {
    const size_t mid = lo + (hi - lo) / 2U;
    if (doc->line_starts[mid] <= byte_pos)
      lo = mid;
    else
      hi = mid;
  }
  return lo;
}

typedef struct {
  size_t start;
  size_t end;
} SdByteRange;

static uint32_t count_cps_range(const MtScriptDoc *doc, SdByteRange range) {
  uint32_t cols = 0U;
  size_t pos = range.start;
  while (pos < range.end) {
    if (!is_utf8_cont(doc_byte_at(doc, pos)))
      ++cols;
    ++pos;
  }
  return cols;
}

static size_t line_end_byte(const MtScriptDoc *doc, size_t line_idx) {
  if (line_idx + 1U < doc->line_count)
    return doc->line_starts[line_idx + 1U] - 1U;
  return doc->total_bytes;
}

static size_t advance_one_cp(const MtScriptDoc *doc, size_t byte_pos) {
  if (byte_pos >= doc->total_bytes)
    return doc->total_bytes;
  size_t p = byte_pos + 1U;
  while (p < doc->total_bytes && is_utf8_cont(doc_byte_at(doc, p)))
    ++p;
  return p;
}

static size_t retreat_one_cp(const MtScriptDoc *doc, size_t byte_pos) {
  if (byte_pos == 0U)
    return 0U;
  size_t p = byte_pos - 1U;
  while (p > 0U && is_utf8_cont(doc_byte_at(doc, p)))
    --p;
  return p;
}

MtResult mt_script_doc_init(MtScriptDoc *doc) {
  if (!doc)
    return MT_ERROR_INVALID_ARGUMENT;
  *doc = (MtScriptDoc){0};
  doc->add_buf = malloc(SD_INIT_ADD_CAP);
  doc->pieces = malloc(SD_INIT_PIECE_CAP * sizeof(MtPiece));
  doc->line_starts = malloc(SD_INIT_LINE_CAP * sizeof(size_t));
  doc->undo_stack =
      calloc((size_t)MT_SCRIPT_UNDO_MAX, sizeof(MtScriptUndoEntry));
  if (!doc->add_buf || !doc->pieces || !doc->line_starts || !doc->undo_stack) {
    mt_script_doc_free(doc);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  doc->add_cap = SD_INIT_ADD_CAP;
  doc->piece_cap = SD_INIT_PIECE_CAP;
  doc->line_cap = SD_INIT_LINE_CAP;
  doc->line_starts[0] = 0U;
  doc->line_count = 1U;
  return MT_SUCCESS;
}

void mt_script_doc_free(MtScriptDoc *doc) {
  if (!doc)
    return;
  clear_undo(doc);
  free(doc->undo_stack);
  free(doc->line_starts);
  free(doc->pieces);
  free(doc->add_buf);
  free(doc->orig_buf);
  *doc = (MtScriptDoc){0};
}

MtResult mt_script_doc_set_text(MtScriptDoc *doc, const char *text,
                                size_t byte_len) {
  if (!doc_valid(doc) || (byte_len > 0U && !text) ||
      byte_len > (size_t)MT_SCRIPT_DOC_MAX_BYTES)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!validate_utf8((SdTextSlice){.text = text, .len = byte_len}))
    return MT_ERROR_INVALID_ARGUMENT;
  char *new_orig = NULL;
  if (byte_len > 0U) {
    new_orig = malloc(byte_len);
    if (!new_orig)
      return MT_ERROR_OUT_OF_MEMORY;
    copy_bytes((SdCopyBytes){.dst = new_orig, .src = text, .len = byte_len});
  }
  clear_undo(doc);
  free(doc->orig_buf);
  doc->orig_buf = new_orig;
  doc->orig_len = byte_len;
  doc->add_len = 0U;
  doc->piece_count = 0U;
  if (byte_len > 0U) {
    doc->pieces[0] = (MtPiece){
        .source = MT_PIECE_ORIG,
        .offset = 0U,
        .length = byte_len,
    };
    doc->piece_count = 1U;
  }
  doc->total_bytes = byte_len;
  doc->cursor_byte = 0U;
  ++doc->revision;
  doc->saved_rev = doc->revision;
  (void)rebuild_lines(doc);
  return MT_SUCCESS;
}

static bool insert_no_undo(MtScriptDoc *doc, MtScriptInsertSpec spec) {
  if (spec.byte_len == 0U)
    return true;
  if (!ensure_add_cap(doc, spec.byte_len))
    return false;
  if (!ensure_piece_cap(doc, doc->piece_count + 2U))
    return false;
  const size_t add_off = doc->add_len;
  copy_bytes((SdCopyBytes){
      .dst = doc->add_buf + add_off, .src = spec.text, .len = spec.byte_len});
  const MtPiece ins = {
      .source = MT_PIECE_ADD,
      .offset = add_off,
      .length = spec.byte_len,
  };

  /* Find piece slot and split if inserting inside a piece. */
  size_t cursor = 0U;
  size_t pos_idx = doc->piece_count;
  size_t split_off = 0U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    if (spec.byte_pos <= cursor + p.length) {
      pos_idx = i;
      split_off = spec.byte_pos - cursor;
      break;
    }
    cursor += p.length;
  }

  if (pos_idx == doc->piece_count) {
    doc->pieces[doc->piece_count++] = ins;
  } else if (split_off == 0U) {
    for (size_t i = doc->piece_count; i > pos_idx; --i)
      doc->pieces[i] = doc->pieces[i - 1U];
    doc->pieces[pos_idx] = ins;
    ++doc->piece_count;
  } else if (split_off == doc->pieces[pos_idx].length) {
    const size_t at = pos_idx + 1U;
    for (size_t i = doc->piece_count; i > at; --i)
      doc->pieces[i] = doc->pieces[i - 1U];
    doc->pieces[at] = ins;
    ++doc->piece_count;
  } else {
    const MtPiece orig = doc->pieces[pos_idx];
    const MtPiece left = {
        .source = orig.source, .offset = orig.offset, .length = split_off};
    const MtPiece right = {
        .source = orig.source,
        .offset = orig.offset + split_off,
        .length = orig.length - split_off,
    };
    for (size_t i = doc->piece_count + 1U; i > pos_idx + 2U; --i)
      doc->pieces[i] = doc->pieces[i - 2U];
    doc->pieces[pos_idx] = left;
    doc->pieces[pos_idx + 1U] = ins;
    doc->pieces[pos_idx + 2U] = right;
    doc->piece_count += 2U;
  }
  doc->add_len += spec.byte_len;
  doc->total_bytes += spec.byte_len;
  if (doc->cursor_byte >= spec.byte_pos)
    doc->cursor_byte += spec.byte_len;
  ++doc->revision;
  return rebuild_lines(doc);
}

MtResult mt_script_doc_insert(MtScriptDoc *doc, MtScriptInsertSpec spec) {
  if (!doc_valid(doc) || (spec.byte_len > 0U && !spec.text))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.byte_pos > doc->total_bytes || !is_utf8_boundary(doc, spec.byte_pos))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.byte_len > (size_t)MT_SCRIPT_DOC_MAX_BYTES - doc->total_bytes)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!validate_utf8((SdTextSlice){.text = spec.text, .len = spec.byte_len}))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.byte_len == 0U)
    return MT_SUCCESS;
  MtScriptUndoEntry snap = {0};
  if (!capture_undo_entry(doc, &snap))
    return MT_ERROR_OUT_OF_MEMORY;
  if (!insert_no_undo(doc, spec)) {
    free_undo_entry(&snap);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  push_undo_entry(doc, snap);
  return MT_SUCCESS;
}

static bool delete_no_undo(MtScriptDoc *doc, MtScriptDeleteSpec spec) {
  if (spec.byte_len == 0U)
    return true;
  if (!ensure_piece_cap(doc, doc->piece_count + 1U))
    return false;
  const size_t del_start = spec.byte_pos;
  const size_t del_end = spec.byte_pos + spec.byte_len;
  size_t next_cap = doc->piece_count + 1U;
  MtPiece *next = malloc(next_cap * sizeof(MtPiece));
  if (!next)
    return false;
  size_t next_count = 0U;
  size_t cursor = 0U;
  for (size_t i = 0U; i < doc->piece_count; ++i) {
    const MtPiece p = doc->pieces[i];
    const size_t p_start = cursor;
    const size_t p_end = cursor + p.length;
    cursor = p_end;
    if (p_end <= del_start || p_start >= del_end) {
      next[next_count++] = p;
      continue;
    }
    if (p_start < del_start) {
      next[next_count++] = (MtPiece){
          .source = p.source,
          .offset = p.offset,
          .length = del_start - p_start,
      };
    }
    if (p_end > del_end) {
      next[next_count++] = (MtPiece){
          .source = p.source,
          .offset = p.offset + (del_end - p_start),
          .length = p_end - del_end,
      };
    }
  }
  free(doc->pieces);
  doc->pieces = next;
  doc->piece_cap = next_cap;
  doc->piece_count = next_count;
  doc->total_bytes -= spec.byte_len;
  if (doc->cursor_byte > del_end)
    doc->cursor_byte -= spec.byte_len;
  else if (doc->cursor_byte > del_start)
    doc->cursor_byte = del_start;
  ++doc->revision;
  return rebuild_lines(doc);
}

MtResult mt_script_doc_delete(MtScriptDoc *doc, MtScriptDeleteSpec spec) {
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.byte_pos > doc->total_bytes ||
      spec.byte_len > doc->total_bytes - spec.byte_pos)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!is_utf8_boundary(doc, spec.byte_pos) ||
      !is_utf8_boundary(doc, spec.byte_pos + spec.byte_len))
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.byte_len == 0U)
    return MT_SUCCESS;
  MtScriptUndoEntry snap = {0};
  if (!capture_undo_entry(doc, &snap))
    return MT_ERROR_OUT_OF_MEMORY;
  if (!delete_no_undo(doc, spec)) {
    free_undo_entry(&snap);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  push_undo_entry(doc, snap);
  return MT_SUCCESS;
}

MtResult mt_script_doc_backspace(MtScriptDoc *doc) {
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (doc->cursor_byte == 0U)
    return MT_SUCCESS;
  const size_t prev = retreat_one_cp(doc, doc->cursor_byte);
  return mt_script_doc_delete(
      doc, (MtScriptDeleteSpec){.byte_pos = prev,
                                .byte_len = doc->cursor_byte - prev});
}

MtResult mt_script_doc_delete_forward(MtScriptDoc *doc) {
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (doc->cursor_byte >= doc->total_bytes)
    return MT_SUCCESS;
  const size_t next = advance_one_cp(doc, doc->cursor_byte);
  return mt_script_doc_delete(
      doc, (MtScriptDeleteSpec){.byte_pos = doc->cursor_byte,
                                .byte_len = next - doc->cursor_byte});
}

void mt_script_doc_move_cursor(MtScriptDoc *doc, MtScriptCursorDir dir) {
  if (!doc_valid(doc))
    return;
  const size_t line_idx = find_line_idx(doc, doc->cursor_byte);
  const size_t lstart = doc->line_starts[line_idx];
  const size_t lend = line_end_byte(doc, line_idx);
  switch (dir) {
  case MT_CUR_LEFT:
    doc->cursor_byte = retreat_one_cp(doc, doc->cursor_byte);
    break;
  case MT_CUR_RIGHT:
    doc->cursor_byte = advance_one_cp(doc, doc->cursor_byte);
    break;
  case MT_CUR_HOME:
    doc->cursor_byte = lstart;
    break;
  case MT_CUR_END:
    doc->cursor_byte = lend;
    break;
  case MT_CUR_UP:
    if (line_idx > 0U) {
      const uint32_t col =
          count_cps_range(
              doc, (SdByteRange){.start = lstart, .end = doc->cursor_byte}) +
          1U;
      (void)mt_script_doc_set_cursor_line_col(
          doc, (MtScriptLineCol){.line = (uint32_t)line_idx, .col = col});
    } else {
      doc->cursor_byte = 0U;
    }
    break;
  case MT_CUR_DOWN:
    if (line_idx + 1U < doc->line_count) {
      const uint32_t col =
          count_cps_range(
              doc, (SdByteRange){.start = lstart, .end = doc->cursor_byte}) +
          1U;
      (void)mt_script_doc_set_cursor_line_col(
          doc,
          (MtScriptLineCol){.line = (uint32_t)(line_idx + 2U), .col = col});
    } else {
      doc->cursor_byte = doc->total_bytes;
    }
    break;
  }
}

MtResult mt_script_doc_cursor_pos(const MtScriptDoc *doc, MtScriptPos *out) {
  if (!doc_valid(doc) || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t line_idx = find_line_idx(doc, doc->cursor_byte);
  const uint32_t col =
      count_cps_range(doc, (SdByteRange){.start = doc->line_starts[line_idx],
                                         .end = doc->cursor_byte}) +
      1U;
  *out = (MtScriptPos){
      .line = (uint32_t)(line_idx + 1U),
      .column = col,
      .byte_offset = doc->cursor_byte,
  };
  return MT_SUCCESS;
}

MtResult mt_script_doc_set_cursor_line_col(MtScriptDoc *doc,
                                           MtScriptLineCol target) {
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  size_t line_idx = target.line > 0U ? (size_t)(target.line - 1U) : 0U;
  if (line_idx >= doc->line_count)
    line_idx = doc->line_count - 1U;
  const size_t start = doc->line_starts[line_idx];
  const size_t end = line_end_byte(doc, line_idx);
  const uint32_t want_col = target.col > 0U ? target.col - 1U : 0U;
  size_t pos = start;
  uint32_t cur_col = 0U;
  while (pos < end && cur_col < want_col) {
    pos = advance_one_cp(doc, pos);
    ++cur_col;
  }
  doc->cursor_byte = pos;
  return MT_SUCCESS;
}

MtResult mt_script_doc_undo(MtScriptDoc *doc, bool *out_applied) {
  if (out_applied)
    *out_applied = false;
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (doc->undo_cursor == 0U)
    return MT_SUCCESS;
  MtScriptUndoEntry redo_snap = {0};
  if (doc->undo_cursor == doc->undo_count) {
    if (!capture_undo_entry(doc, &redo_snap))
      return MT_ERROR_OUT_OF_MEMORY;
    if (doc->undo_count < (size_t)MT_SCRIPT_UNDO_MAX) {
      doc->undo_stack[doc->undo_count++] = redo_snap;
    } else {
      free_undo_entry(&doc->undo_stack[0]);
      for (size_t i = 1U; i < doc->undo_count; ++i)
        doc->undo_stack[i - 1U] = doc->undo_stack[i];
      doc->undo_stack[doc->undo_count - 1U] = redo_snap;
      --doc->undo_cursor;
    }
  }
  --doc->undo_cursor;
  if (!restore_undo_entry(doc, &doc->undo_stack[doc->undo_cursor]))
    return MT_ERROR_OUT_OF_MEMORY;
  ++doc->revision;
  if (out_applied)
    *out_applied = true;
  return MT_SUCCESS;
}

MtResult mt_script_doc_redo(MtScriptDoc *doc, bool *out_applied) {
  if (out_applied)
    *out_applied = false;
  if (!doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (doc->undo_cursor + 1U >= doc->undo_count)
    return MT_SUCCESS;
  ++doc->undo_cursor;
  if (!restore_undo_entry(doc, &doc->undo_stack[doc->undo_cursor]))
    return MT_ERROR_OUT_OF_MEMORY;
  ++doc->revision;
  if (out_applied)
    *out_applied = true;
  return MT_SUCCESS;
}

size_t mt_script_doc_line_count(const MtScriptDoc *doc) {
  if (!doc_valid(doc))
    return 0U;
  return doc->line_count;
}

MtResult mt_script_doc_line_text(const MtScriptDoc *doc,
                                 MtScriptLineRead spec) {
  if (!doc_valid(doc) || !spec.out_buf || spec.cap == 0U ||
      spec.line_idx >= doc->line_count)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t start = doc->line_starts[spec.line_idx];
  size_t end = line_end_byte(doc, spec.line_idx);
  if (end > start && doc_byte_at(doc, end - 1U) == '\r')
    --end;
  const size_t line_len = end - start;
  const size_t copy_len = line_len < spec.cap - 1U ? line_len : spec.cap - 1U;
  size_t written = 0U;
  size_t cursor = 0U;
  for (size_t i = 0U; i < doc->piece_count && written < copy_len; ++i) {
    const MtPiece p = doc->pieces[i];
    const size_t p_start = cursor;
    const size_t p_end = cursor + p.length;
    cursor = p_end;
    if (p_end <= start)
      continue;
    if (p_start >= end)
      break;
    const size_t from = start > p_start ? start - p_start : 0U;
    const size_t avail = p.length - from;
    const size_t take =
        avail < (copy_len - written) ? avail : (copy_len - written);
    copy_bytes((SdCopyBytes){
        .dst = spec.out_buf + written,
        .src = piece_ptr(doc, p) + from,
        .len = take,
    });
    written += take;
  }
  spec.out_buf[written] = '\0';
  if (spec.out_len)
    *spec.out_len = written;
  return MT_SUCCESS;
}

MtResult mt_script_doc_materialize(const MtScriptDoc *doc,
                                   MtScriptMaterializeSpec spec) {
  if (!doc_valid(doc) || !spec.out_buf || spec.cap <= doc->total_bytes)
    return MT_ERROR_INVALID_ARGUMENT;
  materialize_into_raw(doc, spec.out_buf);
  if (spec.out_len)
    *spec.out_len = doc->total_bytes;
  return MT_SUCCESS;
}

bool mt_script_doc_is_dirty(const MtScriptDoc *doc) {
  return doc_valid(doc) && doc->revision != doc->saved_rev;
}

static unsigned char fold_ascii(unsigned char c) {
  if (c >= 'A' && c <= 'Z')
    return (unsigned char)(c + 32U);
  return c;
}

static bool match_at_pos(SdSearchBuf sb, size_t off) {
  if (off + sb.needle_len > sb.hay_len)
    return false;
  for (size_t i = 0U; i < sb.needle_len; ++i) {
    unsigned char a = (unsigned char)sb.hay[off + i];
    unsigned char b = (unsigned char)sb.needle[i];
    if (!sb.case_sensitive) {
      a = fold_ascii(a);
      b = fold_ascii(b);
    }
    if (a != b)
      return false;
  }
  return true;
}

static void fill_match(const MtScriptDoc *doc, SdPosCtx ctx, size_t q_len,
                       MtScriptMatch *out) {
  const size_t line_idx = find_line_idx(doc, ctx.pos);
  const uint32_t col =
      count_cps_range(doc, (SdByteRange){.start = doc->line_starts[line_idx],
                                         .end = ctx.pos}) +
      1U;
  *out = (MtScriptMatch){
      .found = true,
      .byte_pos = ctx.pos,
      .byte_len = q_len,
      .line = (uint32_t)(line_idx + 1U),
      .column = col,
  };
}

MtResult mt_script_doc_find_next(const MtScriptDoc *doc, MtScriptFindSpec spec,
                                 MtScriptMatch *out) {
  if (out)
    *out = (MtScriptMatch){0};
  if (!doc_valid(doc) || !spec.query || spec.query[0] == '\0' || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t q_len = strlen(spec.query);
  if (q_len > doc->total_bytes)
    return MT_SUCCESS;
  char *buf = malloc(doc->total_bytes + 1U);
  if (!buf)
    return MT_ERROR_OUT_OF_MEMORY;
  materialize_into_raw(doc, buf);
  const size_t start = spec.from_byte <= doc->total_bytes ? spec.from_byte : 0U;
  const SdSearchBuf sb = {
      .hay = buf,
      .hay_len = doc->total_bytes,
      .needle = spec.query,
      .needle_len = q_len,
      .case_sensitive = spec.case_sensitive,
  };
  bool found = false;
  size_t hit = 0U;
  for (size_t i = start; i + q_len <= doc->total_bytes; ++i) {
    if (match_at_pos(sb, i)) {
      found = true;
      hit = i;
      break;
    }
  }
  if (!found && start > 0U) {
    for (size_t i = 0U; i < start && i + q_len <= doc->total_bytes; ++i) {
      if (match_at_pos(sb, i)) {
        found = true;
        hit = i;
        break;
      }
    }
  }
  free(buf);
  if (!found)
    return MT_SUCCESS;
  fill_match(doc, (SdPosCtx){.pos = hit}, q_len, out);
  return MT_SUCCESS;
}

size_t mt_script_doc_find_count(const MtScriptDoc *doc, const char *query,
                                bool case_sensitive) {
  if (!doc_valid(doc) || !query || query[0] == '\0')
    return 0U;
  const size_t q_len = strlen(query);
  if (q_len > doc->total_bytes)
    return 0U;
  char *buf = malloc(doc->total_bytes + 1U);
  if (!buf)
    return 0U;
  materialize_into_raw(doc, buf);
  const SdSearchBuf sb = {
      .hay = buf,
      .hay_len = doc->total_bytes,
      .needle = query,
      .needle_len = q_len,
      .case_sensitive = case_sensitive,
  };
  size_t count = 0U;
  size_t i = 0U;
  while (i + q_len <= doc->total_bytes) {
    if (match_at_pos(sb, i)) {
      ++count;
      i += q_len;
    } else {
      ++i;
    }
  }
  free(buf);
  return count;
}

MtResult mt_script_doc_replace_one(MtScriptDoc *doc, MtScriptReplaceSpec spec,
                                   MtScriptMatch *out) {
  if (out)
    *out = (MtScriptMatch){0};
  if (!doc_valid(doc) || !spec.query || spec.query[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;
  const char *rep = spec.replacement ? spec.replacement : "";
  const size_t rep_len = strlen(rep);
  if (!validate_utf8((SdTextSlice){.text = rep, .len = rep_len}))
    return MT_ERROR_INVALID_ARGUMENT;
  MtScriptMatch match = {0};
  const MtResult fr =
      mt_script_doc_find_next(doc,
                              (MtScriptFindSpec){
                                  .query = spec.query,
                                  .from_byte = spec.from_byte,
                                  .case_sensitive = spec.case_sensitive,
                              },
                              &match);
  if (fr != MT_SUCCESS || !match.found)
    return fr;
  if (rep_len > match.byte_len &&
      rep_len - match.byte_len >
          (size_t)MT_SCRIPT_DOC_MAX_BYTES - doc->total_bytes)
    return MT_ERROR_INVALID_ARGUMENT;

  MtScriptUndoEntry snap = {0};
  if (!capture_undo_entry(doc, &snap))
    return MT_ERROR_OUT_OF_MEMORY;
  const bool del_ok =
      delete_no_undo(doc, (MtScriptDeleteSpec){.byte_pos = match.byte_pos,
                                               .byte_len = match.byte_len});
  if (!del_ok ||
      !insert_no_undo(doc, (MtScriptInsertSpec){.byte_pos = match.byte_pos,
                                                .text = rep,
                                                .byte_len = rep_len})) {
    (void)restore_undo_entry(doc, &snap);
    free_undo_entry(&snap);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  push_undo_entry(doc, snap);
  doc->cursor_byte = match.byte_pos + rep_len;
  if (out) {
    *out = match;
    out->byte_len = rep_len;
  }
  return MT_SUCCESS;
}

MtResult mt_script_doc_replace_all(MtScriptDoc *doc, MtScriptReplaceSpec spec,
                                   size_t *out_count) {
  if (out_count)
    *out_count = 0U;
  if (!doc_valid(doc) || !spec.query || spec.query[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;
  const char *rep = spec.replacement ? spec.replacement : "";
  const size_t q_len = strlen(spec.query);
  const size_t rep_len = strlen(rep);
  if (!validate_utf8((SdTextSlice){.text = rep, .len = rep_len}))
    return MT_ERROR_INVALID_ARGUMENT;
  if (q_len > doc->total_bytes)
    return MT_SUCCESS;

  char *src = malloc(doc->total_bytes + 1U);
  if (!src)
    return MT_ERROR_OUT_OF_MEMORY;
  materialize_into_raw(doc, src);
  const SdSearchBuf sb = {
      .hay = src,
      .hay_len = doc->total_bytes,
      .needle = spec.query,
      .needle_len = q_len,
      .case_sensitive = spec.case_sensitive,
  };

  size_t hits = 0U;
  size_t i = 0U;
  while (i + q_len <= doc->total_bytes) {
    if (match_at_pos(sb, i)) {
      ++hits;
      i += q_len;
    } else {
      ++i;
    }
  }
  if (hits == 0U) {
    free(src);
    return MT_SUCCESS;
  }
  const size_t new_len = doc->total_bytes - (hits * q_len) + (hits * rep_len);
  if (new_len > (size_t)MT_SCRIPT_DOC_MAX_BYTES) {
    free(src);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!ensure_add_cap(doc, new_len)) {
    free(src);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  MtScriptUndoEntry snap = {0};
  if (!capture_undo_entry(doc, &snap)) {
    free(src);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  const size_t add_off = doc->add_len;
  char *dst = doc->add_buf + add_off;
  size_t di = 0U;
  i = 0U;
  while (i < doc->total_bytes) {
    if (i + q_len <= doc->total_bytes && match_at_pos(sb, i)) {
      if (rep_len > 0U) {
        copy_bytes((SdCopyBytes){.dst = dst + di, .src = rep, .len = rep_len});
        di += rep_len;
      }
      i += q_len;
    } else {
      dst[di++] = src[i++];
    }
  }
  free(src);

  doc->add_len += new_len;
  doc->piece_count = 0U;
  if (new_len > 0U) {
    doc->pieces[0] = (MtPiece){
        .source = MT_PIECE_ADD,
        .offset = add_off,
        .length = new_len,
    };
    doc->piece_count = 1U;
  }
  doc->total_bytes = new_len;
  if (doc->cursor_byte > new_len)
    doc->cursor_byte = new_len;
  while (doc->cursor_byte > 0U && !is_utf8_boundary(doc, doc->cursor_byte))
    --doc->cursor_byte;
  ++doc->revision;
  if (!rebuild_lines(doc)) {
    (void)restore_undo_entry(doc, &snap);
    free_undo_entry(&snap);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  push_undo_entry(doc, snap);
  if (out_count)
    *out_count = hits;
  return MT_SUCCESS;
}

typedef struct {
  const char *src;
  const char *dst;
} SdRenamePair;

#ifdef _WIN32
static wchar_t *sd_to_wide(const char *utf8) {
  const int n =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *w = calloc((size_t)n, sizeof(wchar_t));
  if (!w)
    return NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, w, n) == 0) {
    free(w);
    return NULL;
  }
  return w;
}

static bool sd_is_symlink(const char *path) {
  wchar_t *w = sd_to_wide(path);
  if (!w)
    return false;
  const DWORD a = GetFileAttributesW(w);
  free(w);
  return a != INVALID_FILE_ATTRIBUTES &&
         (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

static bool sd_is_dir(const char *path) {
  wchar_t *w = sd_to_wide(path);
  if (!w)
    return false;
  const DWORD a = GetFileAttributesW(w);
  free(w);
  return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static FILE *sd_open_read(const char *path) {
  wchar_t *w = sd_to_wide(path);
  if (!w)
    return NULL;
  FILE *fp = _wfopen(w, L"rb");
  free(w);
  return fp;
}

static FILE *sd_open_excl(const char *path) {
  wchar_t *w = sd_to_wide(path);
  if (!w)
    return NULL;
  HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  free(w);
  if (h == INVALID_HANDLE_VALUE)
    return NULL;
  const int fd = _open_osfhandle((intptr_t)h, 0);
  if (fd < 0) {
    CloseHandle(h);
    return NULL;
  }
  return _fdopen(fd, "wb");
}

static void sd_remove(const char *path) {
  wchar_t *w = sd_to_wide(path);
  if (w) {
    (void)DeleteFileW(w);
    free(w);
  }
}

static bool sd_rename_pair(SdRenamePair pair) {
  wchar_t *ws = sd_to_wide(pair.src);
  wchar_t *wd = sd_to_wide(pair.dst);
  if (!ws || !wd) {
    free(ws);
    free(wd);
    return false;
  }
  const BOOL ok = MoveFileExW(ws, wd, MOVEFILE_REPLACE_EXISTING);
  free(ws);
  free(wd);
  return ok != 0;
}
#else
static bool sd_is_symlink(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
}

static bool sd_is_dir(const char *path) {
  struct stat st = {0};
  return lstat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static FILE *sd_open_read(const char *path) { return fopen(path, "rb"); }

static FILE *sd_open_excl(const char *path) {
  const int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
  if (fd < 0)
    return NULL;
  FILE *fp = fdopen(fd, "wb");
  if (!fp) {
    close(fd);
    (void)unlink(path);
  }
  return fp;
}

static void sd_remove(const char *path) { (void)unlink(path); }

static bool sd_rename_pair(SdRenamePair pair) {
  return rename(pair.src, pair.dst) == 0;
}
#endif

static bool valid_script_path(const char *path) {
  if (!path || path[0] == '\0')
    return false;
  const size_t n = strlen(path);
  if (n >= MT_SCRIPT_PATH_MAX)
    return false;
  for (size_t i = 0U; i < n; ++i) {
    if (path[i] == '\r' || path[i] == '\n')
      return false;
  }
  return true;
}

MtResult mt_script_doc_load_file(MtScriptDoc *doc, const char *path) {
  if (!doc_valid(doc) || !valid_script_path(path))
    return MT_ERROR_INVALID_ARGUMENT;
  if (sd_is_symlink(path) || sd_is_dir(path))
    return MT_ERROR_INVALID_ARGUMENT;
  FILE *fp = sd_open_read(path);
  if (!fp)
    return MT_ERROR_IO;
  char *buf = malloc((size_t)MT_SCRIPT_DOC_MAX_BYTES + 1U);
  if (!buf) {
    (void)fclose(fp);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const size_t n = fread(buf, 1U, (size_t)MT_SCRIPT_DOC_MAX_BYTES + 1U, fp);
  const bool io_err = ferror(fp) != 0;
  (void)fclose(fp);
  if (io_err || n > (size_t)MT_SCRIPT_DOC_MAX_BYTES) {
    free(buf);
    return io_err ? MT_ERROR_IO : MT_ERROR_INVALID_ARGUMENT;
  }
  const MtResult res = mt_script_doc_set_text(doc, buf, n);
  free(buf);
  if (res == MT_SUCCESS)
    copy_path(doc->path, path);
  return res;
}

MtResult mt_script_doc_save_file(MtScriptDoc *doc, const char *path) {
  if (!doc_valid(doc) || !valid_script_path(path))
    return MT_ERROR_INVALID_ARGUMENT;
  if (sd_is_symlink(path) || sd_is_dir(path))
    return MT_ERROR_INVALID_ARGUMENT;
  char tmp[MT_SCRIPT_PATH_MAX + 8U];
  const size_t path_len = strlen(path);
  if (path_len + 5U > sizeof(tmp))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < path_len; ++i)
    tmp[i] = path[i];
  tmp[path_len] = '.';
  tmp[path_len + 1U] = 't';
  tmp[path_len + 2U] = 'm';
  tmp[path_len + 3U] = 'p';
  tmp[path_len + 4U] = '\0';
  if (sd_is_symlink(tmp))
    return MT_ERROR_IO;

  char *buf = malloc(doc->total_bytes + 1U);
  if (!buf)
    return MT_ERROR_OUT_OF_MEMORY;
  materialize_into_raw(doc, buf);

  FILE *fp = sd_open_excl(tmp);
  if (!fp) {
    free(buf);
    return MT_ERROR_IO;
  }
  const bool write_ok =
      (doc->total_bytes == 0U ||
       fwrite(buf, 1U, doc->total_bytes, fp) == doc->total_bytes) &&
      fflush(fp) == 0;
  const bool close_ok = fclose(fp) == 0;
  free(buf);
  if (!write_ok || !close_ok) {
    sd_remove(tmp);
    return MT_ERROR_IO;
  }
  if (!sd_rename_pair((SdRenamePair){.src = tmp, .dst = path})) {
    sd_remove(tmp);
    return MT_ERROR_IO;
  }
  copy_path(doc->path, path);
  doc->saved_rev = doc->revision;
  return MT_SUCCESS;
}

static bool is_ident_start(unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_ident_char(unsigned char c) {
  return is_ident_start(c) || (c >= '0' && c <= '9');
}

static bool word_eq(SdTextSlice s, const char *lit) {
  for (size_t i = 0U; i < s.len; ++i) {
    if (lit[i] == '\0' || s.text[i] != lit[i])
      return false;
  }
  return lit[s.len] == '\0';
}

static MtSyntaxKind classify_word(SdTextSlice s) {
  static const char *const kKeywords[] = {
      "let",   "if",          "else",         "while",       "return",
      "fn",    "struct",      "enum",         "true",        "false",
      "yield", "wait_frames", "wait_seconds", "await_event", "len",
  };
  for (size_t i = 0U; i < sizeof(kKeywords) / sizeof(kKeywords[0]); ++i) {
    if (word_eq(s, kKeywords[i]))
      return MT_SYN_KEYWORD;
  }
  if (word_eq(s, "int") || word_eq(s, "bool") || word_eq(s, "fixed") ||
      word_eq(s, "array"))
    return MT_SYN_TYPE;
  return MT_SYN_IDENT;
}

size_t mt_script_tokenize_line(const char *line, size_t line_len,
                               MtSyntaxSpan *out_spans, size_t max_spans) {
  if (!line || line_len == 0U || !out_spans || max_spans == 0U)
    return 0U;
  size_t i = 0U;
  size_t count = 0U;
  while (i < line_len && count < max_spans) {
    const unsigned char c = (unsigned char)line[i];
    const size_t start = i;
    MtSyntaxKind kind = MT_SYN_PLAIN;
    if (c == ' ' || c == '\t' || c == '\r') {
      while (i < line_len &&
             (line[i] == ' ' || line[i] == '\t' || line[i] == '\r'))
        ++i;
      kind = MT_SYN_PLAIN;
    } else if (c == '/' && i + 1U < line_len && line[i + 1U] == '/') {
      i = line_len;
      kind = MT_SYN_COMMENT;
    } else if (c == '"') {
      ++i;
      while (i < line_len && line[i] != '"') {
        if (line[i] == '\\' && i + 1U < line_len)
          i += 2U;
        else
          ++i;
      }
      if (i < line_len && line[i] == '"')
        ++i;
      kind = MT_SYN_STRING;
    } else if (c >= '0' && c <= '9') {
      while (i < line_len && line[i] >= '0' && line[i] <= '9')
        ++i;
      if (i + 1U < line_len && line[i] == '.' && line[i + 1U] >= '0' &&
          line[i + 1U] <= '9') {
        ++i;
        while (i < line_len && line[i] >= '0' && line[i] <= '9')
          ++i;
      }
      kind = MT_SYN_NUMBER;
    } else if (is_ident_start(c)) {
      while (i < line_len && is_ident_char((unsigned char)line[i]))
        ++i;
      kind =
          classify_word((SdTextSlice){.text = line + start, .len = i - start});
    } else if (c >= 0x80U) {
      ++i;
      while (i < line_len && is_utf8_cont((unsigned char)line[i]))
        ++i;
      kind = MT_SYN_IDENT;
    } else {
      ++i;
      kind = MT_SYN_OPERATOR;
    }
    if (start > UINT16_MAX)
      break;
    const size_t slen = i - start;
    out_spans[count++] = (MtSyntaxSpan){
        .start = (uint16_t)start,
        .length = (uint16_t)(slen > UINT16_MAX ? UINT16_MAX : slen),
        .kind = kind,
    };
  }
  return count;
}

void mt_script_session_init(MtScriptSession *sess) {
  if (!sess)
    return;
  *sess = (MtScriptSession){.compiled_rev = UINT64_MAX};
}

void mt_script_session_free(MtScriptSession *sess) {
  mt_script_session_init(sess);
}

MtResult mt_script_session_compile_if_dirty(MtScriptSession *sess,
                                            const MtScriptDoc *doc,
                                            const MtVm2Context *ctx,
                                            bool *out_recompiled) {
  if (out_recompiled)
    *out_recompiled = false;
  if (!sess || !doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  if (sess->compiled_rev == doc->revision &&
      (sess->compile_ok || sess->last_err.line > 0U))
    return sess->compile_ok ? MT_SUCCESS : MT_ERROR_INVALID_ARGUMENT;

  char *buf = malloc(doc->total_bytes + 1U);
  if (!buf)
    return MT_ERROR_OUT_OF_MEMORY;
  materialize_into_raw(doc, buf);

  const uint64_t t0 = sd_now_ns();
  MtVm2Program tmp_prog = {0};
  MtScript2Error tmp_err = {0};
  const MtResult res =
      mt_script2_compile(buf, ctx ? ctx->hosts : NULL,
                         ctx ? ctx->host_count : 0U, &tmp_prog, &tmp_err);
  const uint64_t t1 = sd_now_ns();
  free(buf);

  sess->last_compile_ms = (double)(t1 > t0 ? t1 - t0 : 0ULL) * 1e-6;
  sess->compiled_rev = doc->revision;
  if (out_recompiled)
    *out_recompiled = true;

  if (res == MT_SUCCESS) {
    sess->program = tmp_prog;
    sess->has_program = true;
    sess->compile_ok = true;
    sess->last_err = (MtScript2Error){0};
  } else {
    sess->compile_ok = false;
    sess->last_err = tmp_err;
  }
  return res;
}

MtResult mt_script_session_toggle_bp(MtScriptSession *sess, uint32_t line,
                                     bool *out_enabled) {
  if (out_enabled)
    *out_enabled = false;
  if (!sess || line == 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < sess->bp_count; ++i) {
    if (sess->breakpoints[i] == line) {
      for (size_t k = i + 1U; k < sess->bp_count; ++k)
        sess->breakpoints[k - 1U] = sess->breakpoints[k];
      --sess->bp_count;
      return MT_SUCCESS;
    }
  }
  if (sess->bp_count >= (size_t)MT_VM2_BREAKPOINTS_MAX)
    return MT_ERROR_OUT_OF_MEMORY;
  sess->breakpoints[sess->bp_count++] = line;
  if (out_enabled)
    *out_enabled = true;
  return MT_SUCCESS;
}

bool mt_script_session_has_bp(const MtScriptSession *sess, uint32_t line) {
  if (!sess || line == 0U)
    return false;
  for (size_t i = 0U; i < sess->bp_count; ++i) {
    if (sess->breakpoints[i] == line)
      return true;
  }
  return false;
}

void mt_script_session_clear_bps(MtScriptSession *sess) {
  if (sess)
    sess->bp_count = 0U;
}

static void refresh_debug_watch(MtScriptSession *sess) {
  sess->stack_count = mt_vm2_debug_stack(&sess->vm, &sess->program, sess->stack,
                                         MT_VM2_CALL_STACK_MAX + 1U);
  sess->local_count = mt_vm2_debug_locals(&sess->vm, &sess->program, 0U,
                                          sess->locals, MT_VM2_REGS_MAX);
}

static MtVm2DebugSpec build_debug_spec(const MtScriptSession *sess,
                                       MtVm2StepMode mode) {
  MtVm2DebugSpec spec = {.count = sess->bp_count, .mode = mode};
  for (size_t i = 0U; i < sess->bp_count && i < MT_VM2_BREAKPOINTS_MAX; ++i)
    spec.lines[i] = sess->breakpoints[i];
  return spec;
}

static const char *fault_message(MtVm2Fault fault) {
  switch (fault) {
  case MT_VM2_FAULT_STEP_BUDGET:
    return "Step budget exceeded";
  case MT_VM2_FAULT_CALL_DEPTH:
    return "Call stack overflow";
  case MT_VM2_FAULT_HOST_CALL_BUDGET:
    return "Host call quota exceeded";
  case MT_VM2_FAULT_CAPABILITY_DENIED:
    return "Host capability denied";
  case MT_VM2_FAULT_ARRAY_QUOTA:
    return "Array quota exceeded";
  case MT_VM2_FAULT_OUT_OF_BOUNDS:
    return "Out-of-bounds access";
  case MT_VM2_FAULT_ARITHMETIC:
    return "Arithmetic fault (div by 0 or overflow)";
  case MT_VM2_FAULT_INVALID_OPCODE:
    return "Invalid opcode";
  case MT_VM2_FAULT_INVALID_WAIT:
    return "Invalid coroutine wait argument";
  case MT_VM2_FAULT_HOST_ERROR:
    return "Host callback error";
  case MT_VM2_FAULT_NONE:
  default:
    return "Runtime fault";
  }
}

MtResult mt_script_session_run(MtScriptSession *sess, const MtScriptDoc *doc,
                               const MtVm2Context *ctx, MtVm2Sandbox sandbox) {
  if (!sess || !doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult cr = mt_script_session_compile_if_dirty(sess, doc, ctx, NULL);
  if (cr != MT_SUCCESS)
    return cr;
  const MtResult ir = mt_vm2_init(&sess->vm, &sess->program, sandbox);
  if (ir != MT_SUCCESS)
    return ir;
  sess->debugging = false;
  sess->last_faulted = false;
  sess->active_line = 0U;
  MtVm2DebugStop stop = {0};
  const MtResult rr =
      mt_vm2_debug_step(&sess->vm, &sess->program, ctx,
                        (MtVm2DebugSpec){.mode = MT_VM2_STEP_CONTINUE}, &stop);
  if (rr != MT_SUCCESS) {
    sess->last_faulted = true;
    sess->active_line = stop.line;
    sess->last_err = (MtScript2Error){.line = stop.line, .column = 1U};
    copy_err_msg(sess->last_err.message, fault_message(sess->vm.fault));
    refresh_debug_watch(sess);
    return rr;
  }
  sess->stack_count = 0U;
  sess->local_count = 0U;
  return MT_SUCCESS;
}

MtResult mt_script_session_debug_start(MtScriptSession *sess,
                                       const MtScriptDoc *doc,
                                       const MtVm2Context *ctx,
                                       MtVm2Sandbox sandbox) {
  if (!sess || !doc_valid(doc))
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult cr = mt_script_session_compile_if_dirty(sess, doc, ctx, NULL);
  if (cr != MT_SUCCESS)
    return cr;
  const MtResult ir = mt_vm2_init(&sess->vm, &sess->program, sandbox);
  if (ir != MT_SUCCESS)
    return ir;
  sess->debugging = true;
  sess->last_faulted = false;
  MtVm2DebugStop stop = {0};
  const MtResult rr =
      mt_vm2_debug_step(&sess->vm, &sess->program, ctx,
                        build_debug_spec(sess, MT_VM2_STEP_CONTINUE), &stop);
  if (rr != MT_SUCCESS) {
    sess->last_faulted = true;
    sess->active_line = stop.line;
    sess->last_err = (MtScript2Error){.line = stop.line, .column = 1U};
    copy_err_msg(sess->last_err.message, fault_message(sess->vm.fault));
    refresh_debug_watch(sess);
    return rr;
  }
  if (sess->vm.status == MT_VM2_STATUS_FINISHED) {
    sess->debugging = false;
    sess->active_line = 0U;
    sess->stack_count = 0U;
    sess->local_count = 0U;
    return MT_SUCCESS;
  }
  sess->active_line = stop.line;
  refresh_debug_watch(sess);
  return MT_SUCCESS;
}

MtResult mt_script_session_debug_step(MtScriptSession *sess,
                                      const MtVm2Context *ctx,
                                      MtVm2StepMode mode) {
  if (!sess || !sess->debugging || !sess->has_program)
    return MT_ERROR_INVALID_ARGUMENT;
  MtVm2DebugStop stop = {0};
  const MtResult rr = mt_vm2_debug_step(&sess->vm, &sess->program, ctx,
                                        build_debug_spec(sess, mode), &stop);
  if (rr != MT_SUCCESS) {
    sess->last_faulted = true;
    sess->active_line = stop.line;
    sess->last_err = (MtScript2Error){.line = stop.line, .column = 1U};
    copy_err_msg(sess->last_err.message, fault_message(sess->vm.fault));
    refresh_debug_watch(sess);
    return rr;
  }
  if (sess->vm.status == MT_VM2_STATUS_FINISHED) {
    sess->debugging = false;
    sess->active_line = 0U;
    sess->stack_count = 0U;
    sess->local_count = 0U;
    return MT_SUCCESS;
  }
  sess->active_line = stop.line;
  refresh_debug_watch(sess);
  return MT_SUCCESS;
}

void mt_script_session_debug_stop(MtScriptSession *sess) {
  if (!sess)
    return;
  sess->debugging = false;
  sess->active_line = 0U;
  sess->stack_count = 0U;
  sess->local_count = 0U;
}
