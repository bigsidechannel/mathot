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
  return 0;
}
