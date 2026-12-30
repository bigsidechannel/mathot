#include <float.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static bool contains_id(const uint32_t *ids, size_t count, uint32_t id) {
  for (size_t i = 0U; i < count; ++i) {
    if (ids[i] == id) {
      return true;
    }
  }
  return false;
}

int main(void) {
  MtSpatialGrid2 grid = {0};
  if (mt_spatial2_init(0.0F, &grid) != MT_ERROR_INVALID_ARGUMENT ||
      mt_spatial2_init(-4.0F, &grid) != MT_ERROR_INVALID_ARGUMENT ||
      mt_spatial2_init(NAN, &grid) != MT_ERROR_INVALID_ARGUMENT ||
      mt_spatial2_init(INFINITY, &grid) != MT_ERROR_INVALID_ARGUMENT ||
      mt_spatial2_init(4.0F, nullptr) != MT_ERROR_INVALID_ARGUMENT) {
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
  if (!contains_id(ids, count, 101U) || !contains_id(ids, count, 102U)) {
    fputs("spatial2: beklenen kimlikler bulunamadi\n", stderr);
    return 7;
  }

  /* max_ids == 0 ve max_ids == 1 sinir davranisi */
  count = 99U;
  if (mt_spatial2_query(&grid,
                        (MtSpatialQuery2){.region = q.region,
                                          .out_ids = nullptr,
                                          .max_ids = 0U},
                        &count) != MT_SUCCESS ||
      count != 0U) {
    return 8;
  }
  if (mt_spatial2_query(
          &grid,
          (MtSpatialQuery2){.region = q.region, .out_ids = ids, .max_ids = 1U},
          &count) != MT_SUCCESS ||
      count != 1U || (ids[0] != 101U && ids[0] != 102U)) {
    return 9;
  }

  /* Hucre koordinati int32 tasmasi ve asiri genis ekleme reddi */
  const uint32_t items_before = grid.item_count;
  const uint32_t links_before = grid.link_count;
  if (mt_spatial2_insert(
          &grid, (MtSpatialItem2){200U, {{1.0e30F, 0.0F}, {1.0e30F, 1.0F}}}) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 10;
  }
  if (mt_spatial2_insert(
          &grid,
          (MtSpatialItem2){201U, {{0.0F, 0.0F}, {10000.0F, 10000.0F}}}) !=
      MT_ERROR_OUT_OF_MEMORY) {
    return 11;
  }
  if (grid.item_count != items_before || grid.link_count != links_before) {
    return 12;
  }

  /* Cok genis sorgu alani (FLT_MAX) takilmadan dogrusal yedeklemeyle
     tum eslesen ogeleri dondurmeli */
  const MtSpatialQuery2 huge_q = {
      .region = {{-FLT_MAX, -FLT_MAX}, {FLT_MAX, FLT_MAX}},
      .out_ids = ids,
      .max_ids = 8U,
  };
  if (mt_spatial2_query(&grid, huge_q, &count) != MT_SUCCESS || count != 3U ||
      !contains_id(ids, count, 101U) || !contains_id(ids, count, 102U) ||
      !contains_id(ids, count, 103U)) {
    fputs("spatial2: genis sorgu yedeklemesi basarisiz\n", stderr);
    return 13;
  }

  /* INT32_MIN siniri ve negatif koordinat sorgusu */
  MtSpatialGrid2 edge_grid = {0};
  if (mt_spatial2_init(1.0F, &edge_grid) != MT_SUCCESS) {
    return 14;
  }
  if (mt_spatial2_insert(
          &edge_grid, (MtSpatialItem2){301U,
                                       {{-2147483648.0F, -2147483648.0F},
                                        {-2147483648.0F, -2147483648.0F}}}) !=
      MT_SUCCESS) {
    return 15;
  }
  if (mt_spatial2_insert(
          &edge_grid,
          (MtSpatialItem2){302U,
                           {{2147483648.0F, 0.0F}, {2147483648.0F, 0.0F}}}) !=
      MT_ERROR_INVALID_ARGUMENT) {
    return 16;
  }
  if (mt_spatial2_query(&edge_grid,
                        (MtSpatialQuery2){
                            .region = {{-2147483648.0F, -2147483648.0F},
                                       {-2147483648.0F, -2147483648.0F}},
                            .out_ids = ids,
                            .max_ids = 4U,
                        },
                        &count) != MT_SUCCESS ||
      count != 1U || ids[0] != 301U) {
    return 17;
  }

  /* Bozuk sayac reddi ve dongusel link zinciri korumasi */
  MtSpatialGrid2 bad_grid = grid;
  bad_grid.item_count = MT_SPATIAL2_MAX_ITEMS + 1U;
  if (mt_spatial2_insert(
          &bad_grid, (MtSpatialItem2){400U, {{0.0F, 0.0F}, {1.0F, 1.0F}}}) !=
          MT_ERROR_INVALID_ARGUMENT ||
      mt_spatial2_query(&bad_grid, q, &count) != MT_ERROR_INVALID_ARGUMENT) {
    return 18;
  }

  MtSpatialGrid2 cyclic_grid = grid;
  if (cyclic_grid.link_count > 0U) {
    cyclic_grid.links[0].next_link = 0;
  }
  if (mt_spatial2_query(&cyclic_grid, q, &count) != MT_SUCCESS) {
    return 19;
  }

  /* Sifirlama sonrasi bos sorgu */
  mt_spatial2_clear(&grid);
  if (mt_spatial2_query(&grid, q, &count) != MT_SUCCESS || count != 0U) {
    return 20;
  }
  return 0;
}
