#include <mathot/editor_palette.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static uint32_t utf8_next_cp(const char *s, size_t *pos) {
  const unsigned char b0 = (unsigned char)s[*pos];
  if (b0 == 0U)
    return 0U;
  if (b0 < 0x80U) {
    *pos += 1U;
    return (uint32_t)b0;
  }
  if ((b0 & 0xE0U) == 0xC0U) {
    const unsigned char b1 = (unsigned char)s[*pos + 1U];
    if ((b1 & 0xC0U) == 0x80U) {
      *pos += 2U;
      return ((uint32_t)(b0 & 0x1FU) << 6U) | (uint32_t)(b1 & 0x3FU);
    }
  } else if ((b0 & 0xF0U) == 0xE0U) {
    const unsigned char b1 = (unsigned char)s[*pos + 1U];
    const unsigned char b2 = (unsigned char)s[*pos + 2U];
    if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U) {
      *pos += 3U;
      return ((uint32_t)(b0 & 0x0FU) << 12U) | ((uint32_t)(b1 & 0x3FU) << 6U) |
             (uint32_t)(b2 & 0x3FU);
    }
  } else if ((b0 & 0xF8U) == 0xF0U) {
    const unsigned char b1 = (unsigned char)s[*pos + 1U];
    const unsigned char b2 = (unsigned char)s[*pos + 2U];
    const unsigned char b3 = (unsigned char)s[*pos + 3U];
    if ((b1 & 0xC0U) == 0x80U && (b2 & 0xC0U) == 0x80U &&
        (b3 & 0xC0U) == 0x80U) {
      *pos += 4U;
      return ((uint32_t)(b0 & 0x07U) << 18U) | ((uint32_t)(b1 & 0x3FU) << 12U) |
             ((uint32_t)(b2 & 0x3FU) << 6U) | (uint32_t)(b3 & 0x3FU);
    }
  }
  *pos += 1U;
  return (uint32_t)b0;
}

static uint32_t fold_cp(uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z')
    return cp + 32U;
  /* Common Turkish Latin folding so "İ"/"Ş"/"Ğ"/"Ü"/"Ö"/"Ç" match cleanly. */
  if (cp == 0x0130U) /* İ */
    return 'i';
  if (cp == 0x015EU) /* Ş */
    return 0x015FU;
  if (cp == 0x011EU) /* Ğ */
    return 0x011FU;
  if (cp == 0x00DCU) /* Ü */
    return 0x00FCU;
  if (cp == 0x00D6U) /* Ö */
    return 0x00F6U;
  if (cp == 0x00C7U) /* Ç */
    return 0x00E7U;
  return cp;
}

static bool is_boundary_cp(uint32_t cp) {
  return cp == 0U || cp == ' ' || cp == '\t' || cp == '_' || cp == '-' ||
         cp == '/' || cp == '\\' || cp == '.' || cp == ':' || cp == '>' ||
         cp == '(' || cp == '[';
}

static bool is_ws_byte(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

int32_t mt_palette_fuzzy_score(MtPaletteScoreSpec spec) {
  const char *query = spec.query;
  const char *candidate = spec.candidate;
  if (!candidate)
    return -1;
  if (!query)
    return 0;
  size_t q_start = 0U;
  while (is_ws_byte(query[q_start]))
    ++q_start;
  if (query[q_start] == '\0')
    return 0;

  uint32_t q_cps[64] = {0};
  size_t q_len = 0U;
  size_t q_pos = q_start;
  while (query[q_pos] != '\0' && q_len < 64U) {
    const uint32_t cp = fold_cp(utf8_next_cp(query, &q_pos));
    if (cp != 0U)
      q_cps[q_len++] = cp;
  }
  while (q_len > 0U && q_cps[q_len - 1U] == ' ')
    --q_len;
  if (q_len == 0U)
    return 0;

  size_t c_pos = 0U;
  size_t qi = 0U;
  size_t ci = 0U;
  size_t first_hit = 0U;
  uint32_t prev_cp = 0U;
  bool prev_matched = false;
  int32_t streak = 0;
  int32_t score = 0;

  while (candidate[c_pos] != '\0') {
    const uint32_t raw_cp = utf8_next_cp(candidate, &c_pos);
    const uint32_t cp = fold_cp(raw_cp);
    if (qi < q_len && cp == q_cps[qi]) {
      if (qi == 0U)
        first_hit = ci;
      int32_t pts = 10;
      if (ci == 0U)
        pts += 24;
      else if (is_boundary_cp(prev_cp))
        pts += 16;
      if (prev_matched) {
        ++streak;
        pts += 12 + (streak > 4 ? 12 : streak * 3);
      } else {
        streak = 1;
      }
      if (raw_cp >= 'A' && raw_cp <= 'Z' && ci > 0U &&
          !(prev_cp >= 'A' && prev_cp <= 'Z'))
        pts += 10;
      score += pts;
      prev_matched = true;
      ++qi;
    } else {
      prev_matched = false;
      streak = 0;
      if (qi > 0U && qi < q_len)
        score -= 1;
    }
    prev_cp = raw_cp;
    ++ci;
  }

  if (qi < q_len)
    return -1;
  if (first_hit == 0U && ci == q_len)
    score += 40;
  else if (first_hit == 0U)
    score += 18;
  const int32_t len_penalty = (int32_t)(ci > 60U ? 60U : ci) / 3;
  score -= len_penalty;
  return score < 1 ? 1 : score;
}

typedef struct {
  MtPaletteMatch lhs;
  MtPaletteMatch rhs;
} PalMatchPair;

static bool match_beats(PalMatchPair pair) {
  if (pair.lhs.score != pair.rhs.score)
    return pair.lhs.score > pair.rhs.score;
  return pair.lhs.item_index < pair.rhs.item_index;
}

static void insert_sorted(MtPaletteMatch *out, size_t *count, size_t cap,
                          MtPaletteMatch candidate) {
  if (cap == 0U)
    return;
  size_t pos = *count;
  if (pos < cap) {
    out[pos] = candidate;
    ++(*count);
  } else if (match_beats(
                 (PalMatchPair){.lhs = candidate, .rhs = out[cap - 1U]})) {
    pos = cap - 1U;
    out[pos] = candidate;
  } else {
    return;
  }
  while (pos > 0U &&
         match_beats((PalMatchPair){.lhs = out[pos], .rhs = out[pos - 1U]})) {
    const MtPaletteMatch tmp = out[pos - 1U];
    out[pos - 1U] = out[pos];
    out[pos] = tmp;
    --pos;
  }
}

size_t mt_palette_filter(MtPaletteFilterSpec spec) {
  if (!spec.items || spec.item_count == 0U || !spec.out_matches ||
      spec.max_matches == 0U)
    return 0U;

  const char *q = spec.query ? spec.query : "";
  while (is_ws_byte(*q))
    ++q;

  bool has_cat_filter = false;
  MtPaletteCategory want_cat = MT_PAL_COMMAND;
  if (*q == '>') {
    has_cat_filter = true;
    want_cat = MT_PAL_COMMAND;
    ++q;
  } else if (*q == '@') {
    has_cat_filter = true;
    want_cat = MT_PAL_NODE;
    ++q;
  } else if (*q == '#') {
    has_cat_filter = true;
    want_cat = MT_PAL_ASSET;
    ++q;
  } else if (*q == ',') {
    has_cat_filter = true;
    want_cat = MT_PAL_SETTING;
    ++q;
  } else if (*q == '?') {
    has_cat_filter = true;
    want_cat = MT_PAL_HELP;
    ++q;
  }
  while (is_ws_byte(*q))
    ++q;

  size_t out_count = 0U;
  for (size_t i = 0U; i < spec.item_count; ++i) {
    const MtPaletteItem *it = &spec.items[i];
    if (has_cat_filter && it->category != want_cat)
      continue;
    int32_t best = mt_palette_fuzzy_score(
        (MtPaletteScoreSpec){.query = q, .candidate = it->label});
    if (best >= 0 && *q != '\0')
      best += 20;
    if (it->detail[0] != '\0') {
      const int32_t dscore = mt_palette_fuzzy_score(
          (MtPaletteScoreSpec){.query = q, .candidate = it->detail});
      if (dscore > best)
        best = dscore;
    }
    if (best < 0)
      continue;
    insert_sorted(spec.out_matches, &out_count, spec.max_matches,
                  (MtPaletteMatch){.item_index = i, .score = best});
  }
  return out_count;
}
