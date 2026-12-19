#ifndef MATHOT_SCENE_H
#define MATHOT_SCENE_H
#include <mathot/input.h>
#include <mathot/resources.h>

/** @file scene.h
 * @brief Tek etkin sahne, sabit adım iletimi ve sahneye bağlı sahiplik.
 */

/** @brief Ana iş parçacığından kullanılan sahne yöneticisi. */
typedef struct MtScenes MtScenes;
/** @brief Yalnız enter çağrısında geçerli yükleme bağlamı. */
typedef struct MtSceneScope MtSceneScope;

/** @brief Uygulamanın tanımladığı sahne. Geri çağrılar yöneticiye
 * yeniden giriş yapmaz. Her sahne kendi değişebilir durumunu tutar.
 */
typedef struct {
  const char *name; /**< Benzersiz ve boş olmayan UTF-8 ad. */
  void *user; /**< Uygulamanın yönettiği ve geri çağrılara iletilen veri. */
  /** @brief İsteğe bağlı hazırlık. Başarıda MT_SUCCESS, hatada nedenini verir.
   */
  MtResult (*enter)(MtSceneScope *scope, void *user);
  /** @brief Bir adım için çağrılır. step yalnız çağrı boyunca geçerlidir. */
  void (*step)(void *user, const MtStep *step);
  /** @brief Kısmi hazırlıkta da çalışır. Uygulamanın kaynaklarını bırakır.
   * Sahneye bağlı varlıklar bu çağrıdan sonra yönetici tarafından bırakılır.
   */
  void (*leave)(void *user);
} MtScene;

/** @brief Etkin sahnesi olmayan yönetici oluşturur.
 * @param resources Yöneticiden uzun yaşayan varlık deposu.
 * @param scenes Adları, verileri ve işlevleriyle birlikte yönetici ömrünce
 * geçerli, değişmeyen tanım dizisi. Yalnız step işlevi zorunludur.
 * @param count Pozitif sahne sayısı.
 * @param out Başarıda yöneticiyi alır. mt_scenes_destroy ile bırak.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT veya MT_ERROR_OUT_OF_MEMORY.
 * Hata çıktıyı değiştirmez.
 */
MtResult mt_scenes_create(MtResources *resources, const MtScene *scenes,
                          size_t count, MtScenes **out);
/** @brief Etkin sahneden çıkar, varlıkları ve yöneticiyi bırakır.
 * NULL ve geri çağrı içindeki istekler etkisizdir.
 */
void mt_scenes_destroy(MtScenes *scenes);
/** @brief Etkin sahnenin tanımdaki adını ödünç verir.
 * Yönetici veya etkin sahne yoksa NULL döner.
 */
const char *mt_scenes_active(const MtScenes *scenes);
/** @brief Çağrı boyunca geçerli adla sahneyi seçer. Aynı ad etkisizdir.
 * Önce yeni sahneyi hazırlar. Geçersiz ad, yeniden giriş veya hazırlık
 * hatasında önceki sahne etkin kalır. Başarı MT_SUCCESS döndürür.
 */
MtResult mt_scenes_switch(MtScenes *scenes, const char *name);
/** @brief Tek bir girdi adımını yalnız etkin sahneye iletir.
 * @param scenes Geri çağrı dışında, etkin sahnesi bulunan yönetici.
 * @param step Çağrıda ödünç alınan adım. Bitiş zamanı nanosaniye cinsinden
 * pozitiftir ve geçişler boyunca kesin artar.
 * @return MT_SUCCESS veya geçersiz durumda MT_ERROR_INVALID_ARGUMENT.
 * Hatalı adım sahneye iletilmez, zaman ilerlemez.
 */
MtResult mt_scenes_step(MtScenes *scenes, const MtStep *step);
/** @brief Sahne için varlık edinir. Sahibi yöneticidir.
 * @param scope enter çağrısında verilen bağlam.
 * @param path Yükleme sırasında geçerli mantıksal UTF-8 yol.
 * @param kind İkili içerik veya görsel.
 * @param out Başarıda leave sonuna kadar ödünç kimlik. Elle bırakma.
 * @return MT_SUCCESS veya girdi, tahsis, okuma ya da çözme hatası.
 * Hata önceki edinimleri ve çıktıyı korur.
 */
MtResult mt_scene_acquire(MtSceneScope *scope, const char *path,
                          MtAssetKind kind, MtAsset *out);
#endif
