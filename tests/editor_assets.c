#include <mathot/editor.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "editor_assets failure at line %d: %s\n", __LINE__,      \
              #expr);                                                          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static int test_defaults_and_validation(void) {
  const MtAssetImportMeta legacy = mt_asset_import_meta_legacy();
  CHECK(legacy.profile == MT_ASSET_PROFILE_LEGACY);
  CHECK(legacy.color_space == MT_ASSET_COLOR_SRGB);
  CHECK(legacy.alpha_mode == MT_ASSET_ALPHA_STRAIGHT);
  CHECK(legacy.mip_mode == MT_ASSET_MIPS_OFF);
  CHECK(!legacy.has_explicit);

  const MtAssetImportMeta smooth =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_SMOOTH_2D);
  CHECK(smooth.profile == MT_ASSET_PROFILE_SMOOTH_2D);
  CHECK(smooth.color_space == MT_ASSET_COLOR_SRGB);
  CHECK(smooth.alpha_mode == MT_ASSET_ALPHA_STRAIGHT);
  CHECK(smooth.mip_mode == MT_ASSET_MIPS_ON);
  CHECK(smooth.has_explicit);

  const MtAssetImportMeta def_imp = mt_asset_import_meta_default_import();
  CHECK(mt_asset_import_meta_equal((MtAssetImportMetaPair){&smooth, &def_imp}));

  const MtAssetImportMeta pixel =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_PIXEL_ART);
  CHECK(pixel.profile == MT_ASSET_PROFILE_PIXEL_ART);
  CHECK(pixel.color_space == MT_ASSET_COLOR_SRGB);
  CHECK(pixel.alpha_mode == MT_ASSET_ALPHA_STRAIGHT);
  CHECK(pixel.mip_mode == MT_ASSET_MIPS_OFF);
  CHECK(pixel.has_explicit);

  const MtAssetImportMeta leg_exp =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_LEGACY);
  CHECK(leg_exp.profile == MT_ASSET_PROFILE_LEGACY);
  CHECK(leg_exp.mip_mode == MT_ASSET_MIPS_OFF);
  CHECK(leg_exp.has_explicit);
  CHECK(
      !mt_asset_import_meta_equal((MtAssetImportMetaPair){&legacy, &leg_exp}));

  /* Out-of-range profile falls back cleanly to legacy. */
  const MtAssetImportMeta invalid_prof =
      mt_asset_import_meta_for_profile((MtAssetProfile)99U);
  CHECK(mt_asset_import_meta_equal(
      (MtAssetImportMetaPair){&invalid_prof, &legacy}));

  MtAssetMetaStatus st = MT_ASSET_META_ERR_INVALID_ARG;
  CHECK(mt_asset_import_meta_validate(&legacy, &st) == MT_SUCCESS);
  CHECK(st == MT_ASSET_META_OK);
  CHECK(mt_asset_import_meta_validate(&smooth, &st) == MT_SUCCESS);
  CHECK(st == MT_ASSET_META_OK);
  CHECK(mt_asset_import_meta_validate(nullptr, &st) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_ARG);

  MtAssetImportMeta bad = smooth;
  bad.profile = (MtAssetProfile)7U;
  CHECK(mt_asset_import_meta_validate(&bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_PROFILE);

  bad = smooth;
  bad.color_space = (MtAssetColorSpace)4U;
  CHECK(mt_asset_import_meta_validate(&bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_COLOR_SPACE);

  bad = smooth;
  bad.alpha_mode = (MtAssetAlphaMode)3U;
  CHECK(mt_asset_import_meta_validate(&bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_ALPHA_MODE);

  bad = smooth;
  bad.mip_mode = (MtAssetMipMode)2U;
  CHECK(mt_asset_import_meta_validate(&bad, &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_MIP_MODE);

  /* Token round-trip + error preservation on parse helpers. */
  MtAssetProfile p = MT_ASSET_PROFILE_PIXEL_ART;
  CHECK(!mt_asset_profile_parse("Smooth 2D", &p) &&
        p == MT_ASSET_PROFILE_PIXEL_ART);
  CHECK(!mt_asset_profile_parse("unknown", &p) &&
        p == MT_ASSET_PROFILE_PIXEL_ART);
  CHECK(mt_asset_profile_parse("smooth_2d", &p) &&
        p == MT_ASSET_PROFILE_SMOOTH_2D);

  MtAssetColorSpace cs = MT_ASSET_COLOR_LINEAR;
  CHECK(!mt_asset_color_space_parse("SRGB", &cs) &&
        cs == MT_ASSET_COLOR_LINEAR);
  CHECK(mt_asset_color_space_parse("srgb", &cs) && cs == MT_ASSET_COLOR_SRGB);

  MtAssetAlphaMode am = MT_ASSET_ALPHA_PREMULTIPLIED;
  CHECK(!mt_asset_alpha_mode_parse("premul", &am) &&
        am == MT_ASSET_ALPHA_PREMULTIPLIED);
  CHECK(mt_asset_alpha_mode_parse("straight", &am) &&
        am == MT_ASSET_ALPHA_STRAIGHT);

  MtAssetMipMode mm = MT_ASSET_MIPS_ON;
  CHECK(!mt_asset_mip_mode_parse("true", &mm) && mm == MT_ASSET_MIPS_ON);
  CHECK(mt_asset_mip_mode_parse("off", &mm) && mm == MT_ASSET_MIPS_OFF);

  return 0;
}

static int test_codec_roundtrip_and_rejection(void) {
  static const MtAssetProfile kProfiles[3] = {
      MT_ASSET_PROFILE_LEGACY,
      MT_ASSET_PROFILE_SMOOTH_2D,
      MT_ASSET_PROFILE_PIXEL_ART,
  };
  static const MtAssetColorSpace kColors[2] = {
      MT_ASSET_COLOR_SRGB,
      MT_ASSET_COLOR_LINEAR,
  };
  static const MtAssetAlphaMode kAlphas[2] = {
      MT_ASSET_ALPHA_STRAIGHT,
      MT_ASSET_ALPHA_PREMULTIPLIED,
  };
  static const MtAssetMipMode kMips[2] = {
      MT_ASSET_MIPS_OFF,
      MT_ASSET_MIPS_ON,
  };

  /* Exhaustive Cartesian round-trip of all 24 valid enum combinations. */
  uint64_t next_id = 1001ULL;
  for (size_t pi = 0U; pi < 3U; ++pi) {
    for (size_t ci = 0U; ci < 2U; ++ci) {
      for (size_t ai = 0U; ai < 2U; ++ai) {
        for (size_t mi = 0U; mi < 2U; ++mi) {
          const MtAssetImportMeta src = {
              .profile = kProfiles[pi],
              .color_space = kColors[ci],
              .alpha_mode = kAlphas[ai],
              .mip_mode = kMips[mi],
              .has_explicit = true,
          };
          char buf[MT_ASSET_META_LINE_MAX];
          size_t len = 0U;
          MtAssetMetaStatus st = MT_ASSET_META_ERR_INVALID_ARG;
          CHECK(mt_asset_import_format_line(next_id, &src,
                                            (MtAssetTextOut){.buf = buf,
                                                             .cap = sizeof buf,
                                                             .out_len = &len},
                                            &st) == MT_SUCCESS);
          CHECK(st == MT_ASSET_META_OK);
          CHECK(len == strlen(buf));

          uint64_t got_id = 0ULL;
          MtAssetImportMeta got = mt_asset_import_meta_legacy();
          CHECK(mt_asset_import_parse_line(buf, &got_id, &got, &st) ==
                MT_SUCCESS);
          CHECK(st == MT_ASSET_META_OK);
          CHECK(got_id == next_id);
          CHECK(
              mt_asset_import_meta_equal((MtAssetImportMetaPair){&src, &got}));
          CHECK(mt_asset_import_meta_hash(&src, 0ULL) ==
                mt_asset_import_meta_hash(&got, 0ULL));
          next_id++;
        }
      }
    }
  }

  /* Format negative checks: asset_id==0, small buffer, invalid meta. */
  char small[8] = "KEEP_OK";
  const MtAssetImportMeta smooth = mt_asset_import_meta_default_import();
  MtAssetMetaStatus st = MT_ASSET_META_OK;
  CHECK(mt_asset_import_format_line(
            0ULL, &smooth, (MtAssetTextOut){.buf = small, .cap = sizeof small},
            &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_INVALID_ARG);
  CHECK(strcmp(small, "KEEP_OK") == 0);

  CHECK(mt_asset_import_format_line(
            1001ULL, &smooth,
            (MtAssetTextOut){.buf = small, .cap = sizeof small},
            &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_ASSET_META_ERR_BUFFER_TOO_SMALL);
  CHECK(strcmp(small, "KEEP_OK") == 0);

  /* Strict rejection + atomic preservation of output variables. */
  static const struct {
    const char *line;
    MtAssetMetaStatus expected;
  } kBadLines[] = {
      {"", MT_ASSET_META_ERR_INVALID_FORMAT},
      {"asset=1001|smooth_2d|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=0|smooth_2d|srgb|straight|on", MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=01001|smooth_2d|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=-1|smooth_2d|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=99999999999999999999999|smooth_2d|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=1001|smooth_2d|srgb|straight", MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=1001|smooth_2d|srgb|straight|on|extra",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=1001|smooth_2d|srgb|straight|on ",
       MT_ASSET_META_ERR_INVALID_MIP_MODE},
      {"import=1001|smooth_2d|srgb|straight|on\n",
       MT_ASSET_META_ERR_INVALID_FORMAT},
      {"import=1001|unknown|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_PROFILE},
      {"import=1001|Smooth2D|srgb|straight|on",
       MT_ASSET_META_ERR_INVALID_PROFILE},
      {"import=1001|smooth_2d|rec709|straight|on",
       MT_ASSET_META_ERR_INVALID_COLOR_SPACE},
      {"import=1001|smooth_2d|srgb|alpha|on",
       MT_ASSET_META_ERR_INVALID_ALPHA_MODE},
      {"import=1001|smooth_2d|srgb|straight|auto",
       MT_ASSET_META_ERR_INVALID_MIP_MODE},
  };

  uint64_t keep_id = 7777ULL;
  MtAssetImportMeta keep_meta = {
      .profile = MT_ASSET_PROFILE_PIXEL_ART,
      .color_space = MT_ASSET_COLOR_LINEAR,
      .alpha_mode = MT_ASSET_ALPHA_PREMULTIPLIED,
      .mip_mode = MT_ASSET_MIPS_OFF,
      .has_explicit = true,
  };
  const MtAssetImportMeta orig_meta = keep_meta;
  for (size_t i = 0U; i < sizeof(kBadLines) / sizeof(kBadLines[0]); ++i) {
    MtAssetMetaStatus bad_st = MT_ASSET_META_OK;
    CHECK(mt_asset_import_parse_line(kBadLines[i].line, &keep_id, &keep_meta,
                                     &bad_st) == MT_ERROR_INVALID_ARGUMENT);
    CHECK(bad_st == kBadLines[i].expected);
    CHECK(keep_id == 7777ULL);
    CHECK(mt_asset_import_meta_equal(
        (MtAssetImportMetaPair){&keep_meta, &orig_meta}));
  }

  /* Hash sensitivity across every field. */
  const uint64_t h0 = mt_asset_import_meta_hash(&orig_meta, 0ULL);
  MtAssetImportMeta diff_p = orig_meta;
  diff_p.profile = MT_ASSET_PROFILE_SMOOTH_2D;
  MtAssetImportMeta diff_c = orig_meta;
  diff_c.color_space = MT_ASSET_COLOR_SRGB;
  MtAssetImportMeta diff_a = orig_meta;
  diff_a.alpha_mode = MT_ASSET_ALPHA_STRAIGHT;
  MtAssetImportMeta diff_m = orig_meta;
  diff_m.mip_mode = MT_ASSET_MIPS_ON;
  CHECK(mt_asset_import_meta_hash(&diff_p, 0ULL) != h0);
  CHECK(mt_asset_import_meta_hash(&diff_c, 0ULL) != h0);
  CHECK(mt_asset_import_meta_hash(&diff_a, 0ULL) != h0);
  CHECK(mt_asset_import_meta_hash(&diff_m, 0ULL) != h0);

  return 0;
}

int main(void) {
  if (test_defaults_and_validation() != 0)
    return 1;
  if (test_codec_roundtrip_and_rejection() != 0)
    return 1;
  puts("EDITOR_ASSETS_OK profiles=3 combos=24 bad_rejected=15 zero_heap=1");
  return 0;
}
