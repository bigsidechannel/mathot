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

  /* Uc koordinatlar: float->int32 tasmasi ve INT32_MAX dongu tasmasi olmamali
   */
  if (mt_spatial2_init(1.0F, &grid) != MT_SUCCESS) {
    return 9;
  }
  if (mt_spatial2_insert(
          &grid,
          (MtSpatialItem2){201U, {{1.0e30F, 1.0e30F}, {1.0e30F, 1.0e30F}}}) !=
      MT_SUCCESS) {
    return 10;
  }
  if (mt_spatial2_insert(&grid, (MtSpatialItem2){202U,
                                                 {{-1.0e30F, -1.0e30F},
                                                  {-1.0e30F, -1.0e30F}}}) !=
      MT_SUCCESS) {
    return 11;
  }
  const MtSpatialQuery2 q_hi = {
      .region = {{1.0e30F, 1.0e30F}, {1.0e30F, 1.0e30F}},
      .out_ids = ids,
      .max_ids = 8U,
  };
  if (mt_spatial2_query(&grid, q_hi, &count) != MT_SUCCESS || count != 1U ||
      ids[0] != 201U) {
    fputs("spatial2: yuksek uc koordinat sorgusu basarisiz\n", stderr);
    return 12;
  }

  /* Genis AABB ekleme bellek sinirinda takilmadan reddedilmeli */
  const uint32_t prev_items = grid.item_count;
  const uint32_t prev_links = grid.link_count;
  if (mt_spatial2_insert(
          &grid,
          (MtSpatialItem2){203U, {{-1.0e30F, -1.0e30F}, {1.0e30F, 1.0e30F}}}) !=
      MT_ERROR_OUT_OF_MEMORY) {
    fputs("spatial2: dev AABB reddedilmedi\n", stderr);
    return 13;
  }
  if (grid.item_count != prev_items || grid.link_count != prev_links) {
    return 14;
  }

  /* Genis sorgu alani dogrusal yedekleme ile tum ogeleri hizlica dondurmeli */
  const MtSpatialQuery2 q_huge = {
      .region = {{-1.0e30F, -1.0e30F}, {1.0e30F, 1.0e30F}},
      .out_ids = ids,
      .max_ids = 8U,
  };
  if (mt_spatial2_query(&grid, q_huge, &count) != MT_SUCCESS || count != 2U) {
    fputs("spatial2: genis sorgu yedeklemesi basarisiz\n", stderr);
    return 15;
  }

  /* max_ids == 0 guvenli donus ve kapasite sinirlamasi */
  const MtSpatialQuery2 q_zero = {
      .region = {{-1.0e30F, -1.0e30F}, {1.0e30F, 1.0e30F}},
      .out_ids = NULL,
      .max_ids = 0U,
  };
  if (mt_spatial2_query(&grid, q_zero, &count) != MT_SUCCESS || count != 0U) {
    return 16;
  }
  const MtSpatialQuery2 q_cap = {
      .region = {{-1.0e30F, -1.0e30F}, {1.0e30F, 1.0e30F}},
      .out_ids = ids,
      .max_ids = 1U,
  };
  if (mt_spatial2_query(&grid, q_cap, &count) != MT_SUCCESS || count != 1U) {
    return 17;
  }

  /* Bozuk baglanti dongusu sonsuz donguye girmemeli */
  if (grid.link_count > 0U) {
    grid.links[0].next_link = 0;
    if (mt_spatial2_query(&grid, q_hi, &count) != MT_SUCCESS) {
      return 18;
    }
  }

  /* Bozuk sayaclar gecersiz arguman donmeli */
  grid.item_count = MT_SPATIAL2_MAX_ITEMS + 1U;
  if (mt_spatial2_insert(
          &grid, (MtSpatialItem2){204U, {{0.0F, 0.0F}, {1.0F, 1.0F}}}) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 19;
  }
  if (mt_spatial2_query(&grid, q_hi, &count) != MT_ERROR_INVALID_ARGUMENT) {
    return 20;
  }
  grid.item_count = 0U;
  grid.link_count = MT_SPATIAL2_MAX_LINKS + 1U;
  if (mt_spatial2_query(&grid, q_hi, &count) != MT_ERROR_INVALID_ARGUMENT) {
    return 21;
  }
  return 0;
}
