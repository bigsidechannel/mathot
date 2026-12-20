#ifndef MATHOT_SPLINE_H
#define MATHOT_SPLINE_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <mathot/math3.h>
#include <stdbool.h>
#include <stdint.h>

/** @file spline.h
 * @brief Kübik Bézier, 2D/3D Catmull-Rom eğrileri ve sabit hızlı yay uzunluğu
 * parametreli 2D yol takipçisi (MtPath2).
 */

/** @brief Bir 2D yolda tutulabilecek en fazla kontrol noktası sayısı. */
#define MT_PATH2_MAX_POINTS 64U

/** @brief 2D kübik Bézier eğrisi kontrol noktaları. */
typedef struct {
  MtVec2 p0; /**< Başlangıç noktası. */
  MtVec2 p1; /**< Birinci kontrol kolu. */
  MtVec2 p2; /**< İkinci kontrol kolu. */
  MtVec2 p3; /**< Bitiş noktası. */
} MtCubicBezier2;

/** @brief 2D Catmull-Rom eğrisi segmenti (p1..p2 arası). */
typedef struct {
  MtVec2 p0; /**< Önceki komşu nokta. */
  MtVec2 p1; /**< Segment başlangıcı (t = 0). */
  MtVec2 p2; /**< Segment bitişi (t = 1). */
  MtVec2 p3; /**< Sonraki komşu nokta. */
} MtCatmullRom2;

/** @brief 3D Catmull-Rom eğrisi segmenti (p1..p2 arası). */
typedef struct {
  MtVec3 p0; /**< Önceki komşu nokta. */
  MtVec3 p1; /**< Segment başlangıcı (t = 0). */
  MtVec3 p2; /**< Segment bitişi (t = 1). */
  MtVec3 p3; /**< Sonraki komşu nokta. */
} MtCatmullRom3;

/** @brief Yeni 2D çoklu doğru yolu oluşturma girdisi. */
typedef struct {
  const MtVec2 *points; /**< En az 2 sonlu kontrol noktası dizisi. */
  uint32_t count;       /**< Nokta sayısı [2..MT_PATH2_MAX_POINTS]. */
  bool closed;          /**< Son nokta ilk noktaya kapalı mı? */
} MtPath2Spec;

/** @brief Yay uzunluğu önbellekli 2D yol. */
typedef struct {
  /** Kontrol noktaları. */
  MtVec2 points[MT_PATH2_MAX_POINTS];
  /** Her noktaya kadar birikmiş yay uzunluğu. */
  float cum_lengths[MT_PATH2_MAX_POINTS];
  uint32_t count;     /**< Etkin nokta sayısı. */
  float total_length; /**< Toplam yol uzunluğu (kapalıysa kapanış dahil). */
  bool closed;        /**< Yol kapalı döngü mü? */
} MtPath2;

/** @brief 2D yol örnekleme çıktısı. */
typedef struct {
  MtVec2 position; /**< Örneklenen dünya konumu. */
  MtVec2 tangent;  /**< İlerleme yönündeki birim teğet vektörü. */
} MtPathSample2;

/**
 * @brief 2D kübik Bézier eğrisini t in [0..1] için hesaplar.
 * @param curve Kontrol noktaları.
 * @param t [0..1] aralığına kırpılan parametre.
 * @return Eğri üzerindeki 2D konum.
 */
MtVec2 mt_bezier2_eval(MtCubicBezier2 curve, float t);

/**
 * @brief 2D kübik Bézier eğrisinin t in [0..1] noktasındaki türevini döndürür.
 * @param curve Kontrol noktaları.
 * @param t [0..1] aralığına kırpılan parametre.
 * @return Eğri teğet vektörü (normalize edilmemiş).
 */
MtVec2 mt_bezier2_tangent(MtCubicBezier2 curve, float t);

/**
 * @brief 2D Catmull-Rom segmentini t in [0..1] için (p1..p2 arası) hesaplar.
 * @param seg Dört kontrol noktası.
 * @param t [0..1] aralığına kırpılan parametre.
 * @return Eğri üzerindeki 2D konum.
 */
MtVec2 mt_catmull_rom2_eval(MtCatmullRom2 seg, float t);

/**
 * @brief 3D Catmull-Rom segmentini t in [0..1] için (p1..p2 arası) hesaplar.
 * @param seg Dört 3D kontrol noktası.
 * @param t [0..1] aralığına kırpılan parametre.
 * @return Eğri üzerindeki 3D konum.
 */
MtVec3 mt_catmull_rom3_eval(MtCatmullRom3 seg, float t);

/**
 * @brief Kontrol noktalarından yay uzunluğu önbellekli 2D yol kurar.
 * @param spec Kontrol noktaları, sayısı ve kapalılık bayrağı.
 * @param out Kurulacak yol. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_path2_init(MtPath2Spec spec, MtPath2 *out);

/**
 * @brief Yol üzerinde verilen mesafedeki konum ve birim teğeti hesaplar.
 * Kapalı yollarda mesafe toplam uzunluğa göre modüler sarılır; açık yollarda
 * [0..total_length] aralığına kırpılır.
 * @param path Etkin 2D yol.
 * @param distance Yol başından itibaren mesafe.
 * @param out_sample Konum ve birim teğet çıktısı.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_path2_sample_distance(const MtPath2 *path, float distance,
                                  MtPathSample2 *out_sample);

#endif
