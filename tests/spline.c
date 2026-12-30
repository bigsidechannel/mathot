#include <float.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

int main(void) {
  /* Kubik Bezier uc, orta nokta ve sinir disi/NaN t kirpmasi */
  const MtCubicBezier2 bez = {
      .p0 = {0.0F, 0.0F},
      .p1 = {0.0F, 4.0F},
      .p2 = {4.0F, 4.0F},
      .p3 = {4.0F, 0.0F},
  };
  const MtVec2 b0 = mt_bezier2_eval(bez, 0.0F);
  const MtVec2 b5 = mt_bezier2_eval(bez, 0.5F);
  const MtVec2 b1 = mt_bezier2_eval(bez, 1.0F);
  const MtVec2 bt = mt_bezier2_tangent(bez, 0.5F);
  const MtVec2 b_nan = mt_bezier2_eval(bez, NAN);
  const MtVec2 b_hi = mt_bezier2_eval(bez, 5.0F);
  if (!near_f(b0.x, 0.0F) || !near_f(b1.x, 4.0F) || !near_f(b5.x, 2.0F) ||
      !near_f(b5.y, 3.0F) || !near_f(bt.y, 0.0F) || !near_f(b_nan.x, 0.0F) ||
      !near_f(b_hi.x, 4.0F)) {
    fputs("spline: bezier hesabi hatali\n", stderr);
    return 1;
  }

  /* 2D Catmull-Rom uclari p1 ve p2'den gecmeli */
  const MtCatmullRom2 cr2 = {
      .p0 = {-1.0F, 0.0F},
      .p1 = {0.0F, 0.0F},
      .p2 = {2.0F, 2.0F},
      .p3 = {3.0F, 2.0F},
  };
  const MtVec2 c2_0 = mt_catmull_rom2_eval(cr2, 0.0F);
  const MtVec2 c2_1 = mt_catmull_rom2_eval(cr2, 1.0F);
  if (!near_f(c2_0.x, 0.0F) || !near_f(c2_1.x, 2.0F) || !near_f(c2_1.y, 2.0F)) {
    return 2;
  }

  /* Acik ve kapali MtPath2 yay uzunlugu orneklemesi */
  const MtVec2 square[4] = {
      {0.0F, 0.0F},
      {10.0F, 0.0F},
      {10.0F, 10.0F},
      {0.0F, 10.0F},
  };
  MtPath2 path = {0};
  if (mt_path2_init((MtPath2Spec){square, 4U, true}, &path) != MT_SUCCESS ||
      !near_f(path.total_length, 40.0F)) {
    return 4;
  }
  MtPathSample2 sample = {0};
  if (mt_path2_sample_distance(&path, 15.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 10.0F) || !near_f(sample.position.y, 5.0F) ||
      !near_f(sample.tangent.y, 1.0F)) {
    fputs("spline: path2 ornekleme hatasi\n", stderr);
    return 5;
  }
  /* Kapali yolda 45.0 -> 5.0, -5.0 -> 35.0 ve -1e-30 -> 0.0 sarilmali */
  if (mt_path2_sample_distance(&path, 45.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 5.0F) || !near_f(sample.position.y, 0.0F)) {
    return 6;
  }
  if (mt_path2_sample_distance(&path, -5.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 0.0F) || !near_f(sample.position.y, 5.0F) ||
      !near_f(sample.tangent.y, -1.0F)) {
    return 7;
  }
  if (mt_path2_sample_distance(&path, -1.0e-30F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 0.0F) || !near_f(sample.position.y, 0.0F)) {
    return 8;
  }

  /* Buyuk koordinatlarda (dx*dx float tasmasi) hypot ile sonlu teget */
  const MtVec2 huge_pts[2] = {{-1.0e20F, 0.0F}, {1.0e20F, 0.0F}};
  MtPath2 huge_path = {0};
  if (mt_path2_init((MtPath2Spec){huge_pts, 2U, false}, &huge_path) !=
          MT_SUCCESS ||
      !isfinite(huge_path.total_length)) {
    return 9;
  }
  if (mt_path2_sample_distance(&huge_path, 0.0F, &sample) != MT_SUCCESS ||
      !isfinite(sample.tangent.x) || !near_f(sample.tangent.x, 1.0F) ||
      !near_f(sample.tangent.y, 0.0F)) {
    return 10;
  }

  /* Toplam uzunluk float tasmasi ve NaN nokta reddi */
  const MtVec2 overflow_pts[2] = {{-FLT_MAX, 0.0F}, {FLT_MAX, 0.0F}};
  const MtVec2 nan_pts[2] = {{0.0F, 0.0F}, {NAN, 1.0F}};
  MtPath2 bad_path = {0};
  if (mt_path2_init((MtPath2Spec){overflow_pts, 2U, false}, &bad_path) !=
          MT_ERROR_INVALID_ARGUMENT ||
      mt_path2_init((MtPath2Spec){nan_pts, 2U, false}, &bad_path) !=
          MT_ERROR_INVALID_ARGUMENT) {
    return 11;
  }

  /* Bastaki/sondaki sifir uzunluklu yinelenen noktalarda acik yol tegeti */
  const MtVec2 dup_pts[4] = {
      {0.0F, 0.0F},
      {0.0F, 0.0F},
      {0.0F, 10.0F},
      {0.0F, 10.0F},
  };
  MtPath2 open_path = {0};
  if (mt_path2_init((MtPath2Spec){dup_pts, 4U, false}, &open_path) !=
      MT_SUCCESS) {
    return 12;
  }
  if (mt_path2_sample_distance(&open_path, 0.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.tangent.x, 0.0F) || !near_f(sample.tangent.y, 1.0F)) {
    return 13;
  }
  if (mt_path2_sample_distance(&open_path, 20.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.y, 10.0F) || !near_f(sample.tangent.x, 0.0F) ||
      !near_f(sample.tangent.y, 1.0F)) {
    return 14;
  }

  /* Sifir uzunluklu dejenere yol ve gecersiz distance reddi */
  const MtVec2 zero_pts[2] = {{3.0F, 4.0F}, {3.0F, 4.0F}};
  MtPath2 zero_path = {0};
  if (mt_path2_init((MtPath2Spec){zero_pts, 2U, false}, &zero_path) !=
          MT_SUCCESS ||
      mt_path2_sample_distance(&zero_path, 5.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 3.0F) || !near_f(sample.position.y, 4.0F)) {
    return 15;
  }
  if (mt_path2_sample_distance(&path, NAN, &sample) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 16;
  }
  return 0;
}
