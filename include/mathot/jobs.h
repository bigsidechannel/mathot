#ifndef MATHOT_JOBS_H
#define MATHOT_JOBS_H

#include <mathot/log.h>
#include <stddef.h>

/** @file jobs.h
 * @brief Tek işçili, sınırlı ve kabul sırasını koruyan iş kuyruğu.
 */

/** @brief Sahibi tarafından bir kez yok edilen kapalı kuyruk türü. */
typedef struct MtJobQueue MtJobQueue;

/**
 * @brief İşçide kilit dışında çağrılır. Normal olarak dönmelidir.
 * @param context İş bitene dek geçerli, çağırana ait bağlam. NULL olabilir.
 */
typedef void (*MtJobFn)(void *context);

/**
 * @brief Boş bir kuyruk ve onu tüketen tek bir işçi oluşturur.
 * @param capacity Çalışan iş hariç bekleyebilen iş sayısı. Pozitif olmalı.
 * @param out Başarıda sahibine verilen kuyruk. Hatada değişmez.
 * @return MT_SUCCESS, sıfır veya taşan kapasite ya da NULL çıktıda
 * MT_ERROR_INVALID_ARGUMENT, bellek yoksa MT_ERROR_OUT_OF_MEMORY,
 * işletim sistemi işçiyi başlatamazsa MT_ERROR_INTERNAL.
 */
MtResult mt_job_queue_create(size_t capacity, MtJobQueue **out);

/**
 * @brief Yer açılmasını beklemeden iş gönderir. Çoklu üreticiye uygundur.
 * @param queue Yaşayan kuyruk. Gönderim kapanışla yarışabilir.
 * @param run Başarıda işçide tam bir kez çağrılacak işlev.
 * @param context Kopyalanmayan bağlam. İşlev dönene dek geçerli olmalı.
 * @return MT_SUCCESS, dolu kuyrukta MT_ERROR_OUT_OF_MEMORY, kapalı kuyruk,
 * NULL kuyruk veya NULL işlevde MT_ERROR_INVALID_ARGUMENT. Hata durumunda
 * iş kabul edilmez. Başarıda iş, gönderim dönmeden başlayabilir.
 */
MtResult mt_job_queue_submit(MtJobQueue *queue, MtJobFn run, void *context);

/**
 * @brief Yeni gönderimleri durdurur. Kabul edilen işler tamamlanana dek
 * işçi çalışır. Bu çağrı işlerin bitmesini beklemez. Tekrarlanabilir.
 * @param queue Yaşayan kuyruk. Kendi işçisinden de kapatılabilir.
 * @return MT_SUCCESS veya NULL kuyrukta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_job_queue_close(MtJobQueue *queue);

/**
 * @brief Kuyruğu kapatır, tüm işleri bekler ve kuyruğu serbest bırakır.
 * @param queue Dış üreticilerin artık erişmediği kuyruk. Sahibi tek başına
 * çağırır. NULL etkisizdir. Başarıdan sonra kuyruk kullanılamaz.
 * @return MT_SUCCESS, işçinin kendi kuyruğu için MT_ERROR_INVALID_ARGUMENT
 * veya işçi beklenemezse MT_ERROR_INTERNAL. Hatada bellek bırakılmaz.
 */
MtResult mt_job_queue_destroy(MtJobQueue *queue);

#endif
