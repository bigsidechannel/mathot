#include <mathot/mathot.h>
#include <stdio.h>

int main(void) {
  MtSpatialGrid2 grid = {0};
  if (mt_spatial2_init(0.0F, &grid) != MT_ERROR_INVALID_ARGUMENT) {
    return 1;
  }
  if (mt_spatial2_init(4.0F, &grid) != MT_SUCCESS) {
    return 2;
  }

  /* 3 oge ekle: 101 coklu hucreye yayiliyor, 102 yakin, 103 uzak */
  if (mt_spatial2_insert(
          &grid, (MtSpatialItem2){101U, {{1.0F, 1.0F}, {6.0F, 6.0F}}}) !=
      MT_SUCCESS) {
    return 3;
  }
  if (mt_spatial2_insert(
          &grid, (MtSpatialItem2){102U, {{3.0F, 3.0F}, {3.5F, 3.5F}}}) !=
      MT_SUCCESS) {
    return 4;
  }
  if (mt_spatial2_insert(
          &grid, (MtSpatialItem2){103U, {{50.0F, 50.0F}, {52.0F, 52.0F}}}) !=
      MT_SUCCESS) {
    return 5;
  }

  /* Sorgu 101 ve 102'yi tekil olarak bulmali, 103'u dislamali */
  uint32_t ids[8] = {0};
  size_t count = 0U;
  const MtSpatialQuery2 q = {
      .region = {{0.0F, 0.0F}, {7.0F, 7.0F}},
      .out_ids = ids,
      .max_ids = 8U,
  };
  if (mt_spatial2_query(&grid, q, &count) != MT_SUCCESS || count != 2U) {
    fputs("spatial2: sorgu sayisi hatali\n", stderr);
    return 6;
  }
  bool has101 = false;
  bool has102 = false;
  for (size_t i = 0U; i < count; ++i) {
    if (ids[i] == 101U) {
      has101 = true;
    } else if (ids[i] == 102U) {
      has102 = true;
    }
  }
  if (!has101 || !has102) {
    fputs("spatial2: beklenen kimlikler bulunamadi\n", stderr);
    return 7;
  }

  /* Sifirlama sonrasi bos sorgu */
  mt_spatial2_clear(&grid);
  if (mt_spatial2_query(&grid, q, &count) != MT_SUCCESS || count != 0U) {
    return 8;
  }
  return 0;
}
