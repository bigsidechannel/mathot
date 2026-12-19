#ifndef MATHOT_LOG_H
#define MATHOT_LOG_H

/** @file log.h
 * @brief İşlem sonuçları ve eşzamanlı günlük bildirimi.
 */

/** @brief İşlemin sonucu. Başarı sıfırdır. */
typedef enum {
  MT_SUCCESS = 0,
  MT_ERROR_INVALID_ARGUMENT,
  MT_ERROR_OUT_OF_MEMORY,
  MT_ERROR_IO,
  MT_ERROR_INTERNAL,
  MT_ERROR_UNSUPPORTED
} MtResult;

/** @brief Artan önem sırası. FATAL kendiliğinden programı kapatmaz. */
typedef enum {
  MT_LOG_TRACE,
  MT_LOG_DEBUG,
  MT_LOG_INFO,
  MT_LOG_WARN,
  MT_LOG_ERROR,
  MT_LOG_FATAL
} MtLogLevel;

/** @brief Metinler yalnızca alıcı çağrısı boyunca ödünç verilir. */
typedef struct {
  MtLogLevel level;      /**< Önem düzeyi. */
  MtResult result;       /**< İşlem sonucu. */
  const char *module;    /**< Kaynak modül. */
  const char *operation; /**< İşlem adı. */
  const char *message;   /**< Tanı metni. */
  const char *file;      /**< Kaynak dosya. */
  int line;              /**< Kaynak satırı. */
} MtLogEvent;

/** @brief Olayı çağıranın iş parçacığında tüketir. */
typedef void (*MtLogSink)(const MtLogEvent *event, void *user);

/** @brief Alıcı ve kullanıcı verisinin ömrünü çağıran yönetir. */
typedef struct {
  MtLogLevel minimum; /**< En düşük önem düzeyi. */
  MtLogSink sink;     /**< Eşzamanlı alıcı. */
  void *user;         /**< Alıcının ödünç bağlamı. */
} MtLogger;

/** @brief Salt okunur, statik kod adını veya MT_ERROR_UNKNOWN döndürür. */
const char *mt_result_name(MtResult result);

/** @brief Varsayılan stderr alıcısı ve derleme profiline uygun eşik döndürür.
 */
MtLogger mt_logger_default(void);

/**
 * @brief Eşiği geçen bir olayı alıcıya iletir, sonucu değiştirmeden döndürür.
 * @param logger NULL ise varsayılan günlük kullanılır.
 * @param event Çağrı boyunca geçerli metinler içeren olay.
 * @return Olayın sonucu. NULL alıcı yalnızca çıktıyı kapatır.
 */
MtResult mt_log_emit(const MtLogger *logger, MtLogEvent event);

/** @brief Bir hata sonucunu kaynağında bildirir. Başarı sessizce geçer. */
MtResult mt_report_failure(const MtLogger *logger, MtResult result,
                           const char *module, const char *operation,
                           const char *message, const char *file, int line);

/** @brief Kaynak konumuyla düz metin kaydeder. NULL günlük varsayılanı seçer.
 */
#define MT_LOG(logger, level, module, operation, message)                      \
  mt_log_emit((logger),                                                        \
              (MtLogEvent){(level), MT_SUCCESS, (module), (operation),         \
                           (message), __FILE__, __LINE__})

/** @brief Hatayı oluştuğu satırda bir kez kaydeder ve kodunu döndürür. */
#define MT_FAIL(logger, result, module, operation, message)                    \
  mt_report_failure((logger), (result), (module), (operation), (message),      \
                    __FILE__, __LINE__)

#endif
