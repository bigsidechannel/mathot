#ifndef MATHOT_DEBUG_H
#define MATHOT_DEBUG_H
#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file debug.h
 * @brief Debug ve RelWithDebInfo derlemeleri için geliştirici konsolu.
 */
#ifdef MATHOT_HAS_DEBUG
/** @brief Yalnız oluşturan iş parçacığında kullanılan konsol. */
typedef struct MtConsole MtConsole;

/** @brief Uygulamanın kaydettiği işlemler. İşlevler konsolu kapatmaz
 * veya iç içe komut çalıştırmaz. MT_SUCCESS ya da hata kodu döndürür.
 */
typedef struct {
  void *user; /**< Konsoldan uzun yaşayan uygulama verisi. */
  /** @brief Başarıda sahneyi seçer. Ad yalnız çağrıda geçerlidir. */
  MtResult (*scene)(void *user, const char *name);
  /** @brief Etkin varlıkları yeniler. Hatada çalışan içeriği korur. */
  MtResult (*reload)(void *user);
} MtConsoleActions;

/** @brief Tek bir uygulama karesinin bitişi. */
typedef struct {
  uint64_t time_ns;    /**< Başlangıçla aynı saatten nanosaniye. */
  unsigned draw_calls; /**< Karede gerçekleştirilen çizim sayısı. */
} MtFrameEnd;

/** @brief Son tamamlanan uygulama karesinin duvar saati ölçümleri. */
typedef struct {
  uint64_t frames;     /**< Tamamlanan ölçüm sayısı. */
  double milliseconds; /**< Başlangıç ve bitiş arası, beklemeler dahil. */
  double fps;          /**< Anlık kare hızı, 1000 / milliseconds. */
  unsigned draw_calls; /**< O karede bildirilen çizim çağrıları. */
} MtMetrics;

/** @brief İşlemleri kopyalar. İki geri çağrı da zorunludur.
 * Başarıda out konsolu alır. mt_console_destroy ile bırak.
 * Geçersiz girdi veya tahsis hatası çıktıyı korur.
 */
MtResult mt_console_create(MtConsoleActions actions, MtConsole **out);
/** @brief Açık ölçümü iptal edip konsolu bırakır. NULL etkisizdir. */
void mt_console_destroy(MtConsole *console);
/** @brief Tek komut çalıştırır. Komut çağrıda geçerli, sıfır sonlu ASCII.
 * fps ve log görünümü açıp kapatır. scene AD ve reload kayıtlı işlemleri
 * çağırır. AD 1–63 harf, rakam, alt çizgi veya tire içerir.
 * Başarı MT_SUCCESS, tanımsız komut veya eksik veri MT_ERROR_INVALID_ARGUMENT,
 * uygulama hatası kendi kodunu döndürür. Hata geçmişe yazılır.
 */
MtResult mt_console_command(MtConsole *console, const char *command);
/** @brief FPS görünümü açık mı? NULL için false. */
bool mt_console_fps_visible(const MtConsole *console);
/** @brief Günlük görünümü açık mı? NULL için false. */
bool mt_console_log_visible(const MtConsole *console);
/** @brief Konsol ömrü boyunca geçerli günlük alıcısı döndürür.
 * NULL için sessiz alıcı. Kayıt metnini kopyalar.
 */
MtLogger mt_console_logger(MtConsole *console);
/** @brief En yenisi 0 olmak üzere son 16 satırdan birini ödünç verir.
 * Sonraki kayda veya kapanışa kadar geçerlidir. Eksikse NULL döner.
 */
const char *mt_console_line(const MtConsole *console, unsigned index);

/** @brief Artan zaman kaynağından nanosaniye cinsinden başlangıç kaydeder.
 * Açık ölçüm veya NULL durumunda MT_ERROR_INVALID_ARGUMENT, aksi halde
 * MT_SUCCESS döner. Hata önceki durumu korur.
 */
MtResult mt_console_begin_frame(MtConsole *console, uint64_t time_ns);
/** @brief Ölçümü bitirir. Aynı kaynaktan başlangıçtan büyük bitiş zamanı
 * (ns) ve karedeki çizim çağrısı sayısını alır. Başarıda MT_SUCCESS,
 * geçersiz durumda MT_ERROR_INVALID_ARGUMENT döner. Hata açık ölçümü
 * ve son tamamlanan değerleri korur.
 */
MtResult mt_console_end_frame(MtConsole *console, MtFrameEnd end);
/** @brief Açık ölçümü sayaçları değiştirmeden bırakır. NULL etkisiz. */
void mt_console_cancel_frame(MtConsole *console);
/** @brief Son ölçüm kopyası. İlk bitişten önce ve NULL için sıfırlar. */
MtMetrics mt_console_metrics(const MtConsole *console);
#endif
#endif
