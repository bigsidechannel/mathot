#ifndef MATHOT_TILEMAP_H
#define MATHOT_TILEMAP_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/physics2.h>
#include <stddef.h>
#include <stdint.h>

#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>
#endif

/** @file tilemap.h
 * @brief Dünya koordinatlı 2D karo haritası dönüşümleri ve görünürlük seçimi.
 */

/** @brief Satır-öncelikli 2D karo haritası. Sıfır kimlikli karo boştur. */
typedef struct {
  const uint32_t *tiles; /**< columns * rows uzunluğunda karo dizisi. */
  uint32_t columns;      /**< Pozitif sütun sayısı. */
  uint32_t rows;         /**< Pozitif satır sayısı. */
  MtVec2 origin;         /**< (0, 0) hücresinin alt-sol dünya konumu. */
  MtVec2 tile_size;      /**< Pozitif karo genişlik ve yüksekliği. */
} MtTilemap2;

/** @brief İşaretli karo hücre koordinatı (sütun sağa, satır yukarı artar). */
typedef struct {
  int32_t column; /**< Yatay hücre dizini. */
  int32_t row;    /**< Dikey hücre dizini. */
} MtTileCoord;

/** @brief Harita sınırlarına kırpılmış [min, max) görünür hücre aralığı. */
typedef struct {
  uint32_t min_column; /**< Kapsayıcı en küçük sütun. */
  uint32_t min_row;    /**< Kapsayıcı en küçük satır. */
  uint32_t max_column; /**< Hariç en büyük sütun. */
  uint32_t max_row;    /**< Hariç en büyük satır. */
} MtTileBounds;

/**
 * @brief Harita boyutlarının, başlangıcının ve karo ölçüsünün geçerliliğini
 * denetler.
 * @param map Doğrulanacak karo haritası.
 * @return MT_SUCCESS veya geçersiz girdi ya da boyut taşmasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_validate(MtTilemap2 map);

/**
 * @brief Dünya koordinatını kapsayan işaretli hücre dizinine çevirir.
 * Alt ve sol sınırlar hücreye dahildir (floor tabanlı).
 * @param map Geçerli karo haritası.
 * @param world Sonlu dünya koordinatı.
 * @param out Başarıda hücre koordinatını alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da int32 taşmasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_world_to_cell(MtTilemap2 map, MtVec2 world,
                                  MtTileCoord *out);

/**
 * @brief Hücre koordinatının dünya merkez noktasını hesaplar.
 * @param map Geçerli karo haritası.
 * @param cell İşaretli hücre koordinatı.
 * @param out_center Başarıda merkez noktasını alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da float taşmasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_cell_to_world(MtTilemap2 map, MtTileCoord cell,
                                  MtVec2 *out_center);

/**
 * @brief Hücrenin dünya koordinatlarındaki eksen hizalı sınır kutusunu verir.
 * @param map Geçerli karo haritası.
 * @param cell İşaretli hücre koordinatı.
 * @param out_bounds Başarıda sınır kutusunu alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da float taşmasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_cell_bounds(MtTilemap2 map, MtTileCoord cell,
                                MtAabb2 *out_bounds);

/**
 * @brief Belirtilen hücredeki karo kimliğini okur. Harita dışı hücreler 0
 * (boş) döndürür.
 * @param map Geçerli karo haritası.
 * @param cell Okunacak hücre koordinatı.
 * @param out_tile Başarıda karo kimliğini alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz harita ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_get(MtTilemap2 map, MtTileCoord cell, uint32_t *out_tile);

/**
 * @brief Verilen kamera ve yüzey boyutunda görünen harita hücre aralığını
 * hesaplar. Kamera tamamen harita dışındaysa boş aralık (min == max) döner.
 * @param map Geçerli karo haritası.
 * @param camera Sonlu kamera ve pozitif yakınlık.
 * @param width Pozitif yüzey genişliği (piksel).
 * @param height Pozitif yüzey yüksekliği (piksel).
 * @param out Başarıda görünür hücre aralığını alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da dönüşüm hatasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_visible_bounds(MtTilemap2 map, MtCamera2 camera,
                                   uint32_t width, uint32_t height,
                                   MtTileBounds *out);

/**
 * @brief Kamerayı verilen yüzey boyutunda harita dünya sınırları içinde
 * tutacak şekilde kırpar. Görünüm haritadan büyükse ilgili eksende harita
 * merkezine sabitler.
 * @param map Geçerli karo haritası.
 * @param camera Sonlu kamera ve pozitif yakınlık.
 * @param width Pozitif yüzey genişliği (piksel).
 * @param height Pozitif yüzey yüksekliği (piksel).
 * @param out Başarıda kırpılmış kamerayı alan bellek. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da dönüşüm hatasında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_tilemap_clamp_camera(MtTilemap2 map, MtCamera2 camera,
                                 uint32_t width, uint32_t height,
                                 MtCamera2 *out);

#ifdef MATHOT_HAS_GRAPHICS
/**
 * @brief Görünen boş olmayan karoları verilen paletle çizim kuyruğuna ekler.
 * Karo kimliği k >= 1 için palette[k - 1] dokusu kullanılır.
 * @param renderer Açık çizici.
 * @param camera Sonlu kamera ve pozitif yakınlık.
 * @param width Pozitif yüzey genişliği (piksel).
 * @param height Pozitif yüzey yüksekliği (piksel).
 * @param map Geçerli karo haritası.
 * @param palette Doku paleti. Görünür boş olmayan karo varsa yeterli boyutta
 * olmalı.
 * @param palette_count Paletteki doku sayısı.
 * @param tint Doğrusal RGBA çarpanı.
 * @return MT_SUCCESS veya geçersiz girdi, taşan karo kimliği ya da çizici
 * hatasında ilgili hata kodu.
 */
MtResult mt_renderer_tilemap(MtRenderer *renderer, MtCamera2 camera,
                             uint32_t width, uint32_t height, MtTilemap2 map,
                             const MtTexture *palette, size_t palette_count,
                             MtColor tint);
#endif

#endif
