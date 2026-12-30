#include <mathot/mathot.h>
#include "check.h"
#include <math.h>

static bool near(float a, float b) { return fabsf(a - b) < 1e-4f; }

int main(void) {
  const MtRect vp = {0, 0, 800, 600};
  const MtVec2 size = {120, 40};
  MtRect out = {99, 99, 99, 99};

  // Geçersiz girdiler çıktıyı korumalı.
  CHECK(mt_ui_anchor_rect(vp, size, MT_ALIGN_START, MT_ALIGN_START,
                          (MtVec2){0, 0}, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_anchor_rect((MtRect){0, 0, 0, 600}, size, MT_ALIGN_START,
                          MT_ALIGN_START, (MtVec2){0, 0},
                          &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_anchor_rect(vp, (MtVec2){-1, 40}, MT_ALIGN_START, MT_ALIGN_START,
                          (MtVec2){0, 0}, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_anchor_rect(vp, size, MT_ALIGN_START, MT_ALIGN_START,
                          (MtVec2){NAN, 0}, &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out.x == 99 && out.y == 99);

  // Sol-üst, merkez ve sağ-alt hizalamaları.
  CHECK(mt_ui_anchor_rect(vp, size, MT_ALIGN_START, MT_ALIGN_START,
                          (MtVec2){16, 12}, &out) == MT_SUCCESS);
  CHECK(near(out.x, 16) && near(out.y, 12) && near(out.width, 120) &&
        near(out.height, 40));

  CHECK(mt_ui_anchor_rect(vp, size, MT_ALIGN_CENTER, MT_ALIGN_CENTER,
                          (MtVec2){0, 0}, &out) == MT_SUCCESS);
  CHECK(near(out.x, 340) && near(out.y, 280));

  CHECK(mt_ui_anchor_rect(vp, size, MT_ALIGN_END, MT_ALIGN_END,
                          (MtVec2){16, 12}, &out) == MT_SUCCESS);
  CHECK(near(out.x, 664) && near(out.y, 548));

  // Farklı pencere boyutunda (1200 x 760) aynı sağ-alt kuralı kenardan
  // uzaklığı korur.
  const MtRect wide = {0, 0, 1200, 760};
  CHECK(mt_ui_anchor_rect(wide, size, MT_ALIGN_END, MT_ALIGN_END,
                          (MtVec2){16, 12}, &out) == MT_SUCCESS);
  CHECK(near(out.x, 1064) && near(out.y, 708));

  // UTF-8 Türkçe metin ölçümü.
  MtVec2 measured = {77, 77};
  CHECK(mt_ui_text_measure(NULL, 2, &measured) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("test", 0, &measured) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("test", NAN, &measured) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("\xFF", 2, &measured) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("\xC3", 2, &measured) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("\xC0\xAF", 2, &measured) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_measure("\xED\xA0\x80", 2, &measured) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(measured.x == 77 && measured.y == 77);

  CHECK(mt_ui_text_measure("", 2, &measured) == MT_SUCCESS);
  CHECK(near(measured.x, 0) && near(measured.y, 0));

  // "ÇĞİŞÖÜçğışöü 45°" -> 16 kod noktası -> genişlik (16*6 - 1)*2 = 190,
  // yükseklik 11*2 = 22.
  CHECK(mt_ui_text_measure("ÇĞİŞÖÜçğışöü 45°", 2, &measured) == MT_SUCCESS);
  CHECK(near(measured.x, 190) && near(measured.y, 22));

  // İki satırlı metin: ilk satır 8, ikinci satır 11 kod noktası -> 65 x 24
  // (scale=1).
  CHECK(mt_ui_text_measure("Açı: 45°\nHız: 10 m/s", 1, &measured) ==
        MT_SUCCESS);
  CHECK(near(measured.x, 65) && near(measured.y, 24));

  // 09.05: UTF-8 Turkce metin sarma, max_lines kirpma ve hata korumasi.
  const char *sample = "Çiftçi Ğürkan: İleri Şehir Özeti 45°";
  const float widths[3] = {60.0f, 96.0f, 120.0f};
  for (size_t wi = 0; wi < 3; ++wi) {
    char wrapped[256];
    MtUiTextLayout lay = {0};
    CHECK(mt_ui_text_wrap(sample, (MtUiTextWrapSpec){1.0f, widths[wi], 0}, NULL,
                          0, &lay) == MT_SUCCESS);
    CHECK(lay.bytes_needed > 0 && lay.bytes_needed < sizeof(wrapped));
    CHECK(mt_ui_text_wrap(sample, (MtUiTextWrapSpec){1.0f, widths[wi], 0},
                          wrapped, sizeof(wrapped), &lay) == MT_SUCCESS);
    CHECK(!lay.truncated && lay.line_count >= 2);
    CHECK(mt_ui_text_measure(wrapped, 1.0f, &measured) == MT_SUCCESS);
    CHECK(measured.x <= widths[wi] + 1e-4f);
  }

  // Bosluksuz uzun Turkce kelime kod noktasi sinirinda bolunmeli.
  char long_buf[256];
  MtUiTextLayout long_lay = {0};
  CHECK(mt_ui_text_wrap("ŞehirlileştirmeÖlçütü",
                        (MtUiTextWrapSpec){1.0f, 48.0f, 0}, long_buf,
                        sizeof(long_buf), &long_lay) == MT_SUCCESS);
  CHECK(long_lay.line_count >= 3 && !long_lay.truncated);
  CHECK(mt_ui_text_measure(long_buf, 1.0f, &measured) == MT_SUCCESS);
  CHECK(measured.x <= 48.0f + 1e-4f);

  // max_lines siniri "..." ile kirpma uretmeli ve satir sinirini korumali.
  char trunc_buf[256];
  MtUiTextLayout trunc_lay = {0};
  CHECK(mt_ui_text_wrap(sample, (MtUiTextWrapSpec){1.0f, 72.0f, 2}, trunc_buf,
                        sizeof(trunc_buf), &trunc_lay) == MT_SUCCESS);
  CHECK(trunc_lay.truncated && trunc_lay.line_count == 2);
  CHECK(mt_ui_text_measure(trunc_buf, 1.0f, &measured) == MT_SUCCESS);
  CHECK(measured.x <= 72.0f + 1e-4f);

  // Gecersiz UTF-8, dar kutu ve kucuk tampon ciktiyi korumali.
  char sentinel[8] = "KEEP";
  MtUiTextLayout keep_lay = {.line_count = 99};
  CHECK(mt_ui_text_wrap("\xC3", (MtUiTextWrapSpec){1.0f, 60.0f, 0}, sentinel,
                        sizeof(sentinel),
                        &keep_lay) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_wrap("abc", (MtUiTextWrapSpec){1.0f, 4.0f, 0}, sentinel,
                        sizeof(sentinel),
                        &keep_lay) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_text_wrap("uzun metin denemesi",
                        (MtUiTextWrapSpec){1.0f, 60.0f, 0}, sentinel, 4,
                        &keep_lay) == MT_ERROR_OUT_OF_MEMORY);
  CHECK(sentinel[0] == 'K' && sentinel[1] == 'E' && sentinel[2] == 'E' &&
        sentinel[3] == 'P' && keep_lay.line_count == 99);
  return 0;
}
