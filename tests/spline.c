#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

int main(void) {
  /* Kubik Bezier uc ve orta nokta */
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
  if (!near_f(b0.x, 0.0F) || !near_f(b1.x, 4.0F) || !near_f(b5.x, 2.0F) ||
      !near_f(b5.y, 3.0F) || !near_f(bt.y, 0.0F)) {
    fputs("spline: bezier hesabi hatali\n", stderr);
    return 1;
  }

  /* 2D ve 3D Catmull-Rom uclari p1 ve p2'den gecmeli */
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

  const MtCatmullRom3 cr3 = {
      .p0 = {0.0F, 0.0F, -1.0F},
      .p1 = {0.0F, 0.0F, 0.0F},
      .p2 = {0.0F, 0.0F, 4.0F},
      .p3 = {0.0F, 0.0F, 5.0F},
  };
  const MtVec3 c3_mid = mt_catmull_rom3_eval(cr3, 0.5F);
  if (!near_f(c3_mid.z, 2.0F)) {
    return 3;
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
  /* Kapali yolda 45.0 -> 5.0 sarilmali */
  if (mt_path2_sample_distance(&path, 45.0F, &sample) != MT_SUCCESS ||
      !near_f(sample.position.x, 5.0F) || !near_f(sample.position.y, 0.0F)) {
    return 6;
  }
  return 0;
}
