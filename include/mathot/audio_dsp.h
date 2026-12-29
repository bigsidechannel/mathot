#ifndef MATHOT_AUDIO_DSP_H
#define MATHOT_AUDIO_DSP_H

#include <mathot/log.h>
#include <mathot/math3.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file audio_dsp.h
 * @brief 2D/3B uzamsal ses zayıflama/panning, mikser veri yolu kazancı ve
 * tek kutuplu alçak geçiren (low-pass) DSP filtresi.
 */

/** @brief Mikser ses veri yolu kimlikleri. */
typedef enum {
  MT_AUDIO_BUS_MUSIC = 0, /**< Müzik kanalı. */
  MT_AUDIO_BUS_SFX = 1,   /**< Ses efektleri kanalı. */
  MT_AUDIO_BUS_VOICE = 2  /**< Konuşma/diyalog kanalı. */
} MtAudioBus;

/** @brief 3B dinleyici konumu ve sağ eksen yönü. */
typedef struct {
  MtVec3 position; /**< Dinleyici konumu. */
  MtVec3 right;    /**< Dinleyicinin sağ yön vektörü. */
} MtSpatialListener;

/** @brief Uzamsal ses kaynağı parametreleri. */
typedef struct {
  MtVec3 position; /**< Kaynak konumu. */
  float ref_dist;  /**< Tam ses uzaklığı (> 0). */
  float max_dist;  /**< En fazla duyulma uzaklığı (> ref_dist). */
  float rolloff;   /**< Mesafe zayıflama katsayısı (>= 0). */
} MtSpatialSource;

/** @brief Hesaplanmış stereo sol/sağ kazanç ve mesafe zayıflaması. */
typedef struct {
  float left;        /**< Sol kanal kazancı [0..1]. */
  float right;       /**< Sağ kanal kazancı [0..1]. */
  float attenuation; /**< Mesafe zayıflama faktörü [0..1]. */
} MtStereoGains;

/** @brief Ana ve alt kanal ses düzeylerini tutan mikser durumu. */
typedef struct {
  float master; /**< Ana kazanç [0..1]. */
  float music;  /**< Müzik kanalı [0..1]. */
  float sfx;    /**< Efekt kanalı [0..1]. */
  float voice;  /**< Konuşma kanalı [0..1]. */
  bool muted;   /**< Tüm sesler kapalı mı? */
} MtAudioMixer;

/** @brief Tek kutuplu alçak geçiren filtre kurulum parametreleri. */
typedef struct {
  float cutoff_hz;      /**< Kesim frekansı (Hz, > 0). */
  float sample_rate_hz; /**< Örnekleme hızı (Hz, > 0). */
} MtLowpassSpec;

/** @brief Tek kutuplu alçak geçiren DSP filtresi durumu. */
typedef struct {
  float alpha; /**< Yumuşatma katsayısı (0..1]. */
  float state; /**< Önceki örnek değeri. */
} MtLowpassFilter;

/**
 * @brief Dinleyici ve kaynak konumuna göre stereo kazançları hesaplar.
 * @param listener Dinleyici tanımı.
 * @param source Kaynak tanımı.
 * @param out Hesaplanan sol/sağ kazançlar.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_spatial_gains(const MtSpatialListener *listener,
                                const MtSpatialSource *source,
                                MtStereoGains *out);

/**
 * @brief Belirtilen mikser kanalının etkin doğrusal kazancını hesaplar.
 * @param mixer Mikser durumu.
 * @param bus Hedef kanal.
 * @param out_gain Etkin kazanç [0..1].
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_mixer_gain(const MtAudioMixer *mixer, MtAudioBus bus,
                             float *out_gain);

/**
 * @brief Tek kutuplu alçak geçiren DSP filtresini başlatır.
 * @param spec Kesim frekansı ve örnekleme hızı.
 * @param out Başlatılacak filtre.
 * @return MT_SUCCESS veya geçersiz frekansta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_dsp_lowpass_init(MtLowpassSpec spec, MtLowpassFilter *out);

/**
 * @brief Mono kayan noktalı örnek dizisine yerinde alçak geçiren filtre
 * uygular.
 * @param filter Etkin filtre durumu.
 * @param samples İşlenecek örnek dizisi.
 * @param count Örnek sayısı.
 * @return MT_SUCCESS veya NULL girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_dsp_lowpass_apply(MtLowpassFilter *filter, float *samples,
                              size_t count);

/** @brief Çoklu veri yolu mikserinde desteklenen kanal sayısı. */
enum { MT_AUDIO_BUS_COUNT = 3 };

/** @brief Tek bir mikser veri yolunun seviye, susturma ve solo durumu. */
typedef struct {
  float volume; /**< Kanal ses düzeyi [0..1]. */
  bool muted;   /**< Kanal susturulmuş mu? */
  bool solo;    /**< Kanal solo olarak dinleniyor mu? */
} MtAudioBusState;

/** @brief Solo ve susturma destekli çoklu veri yolu ses mikseri durumu. */
typedef struct {
  float master; /**< Ana kazanç [0..1]. */
  bool muted;   /**< Tüm kanallar susturulmuş mu? */
  MtAudioBusState
      buses[MT_AUDIO_BUS_COUNT]; /**< MT_AUDIO_BUS_* dizinli kanal durumları. */
} MtAudioBusMixer;

/**
 * @brief Varsayılan açık çoklu veri yolu ses mikserini döndürür.
 * @return Ana ve tüm alt kanalları 1.0, susturma ve solo kapalı mikser.
 */
MtAudioBusMixer mt_audio_bus_mixer_default(void);

/**
 * @brief Susturma ve solo kurallarıyla belirtilen kanalın etkin doğrusal
 * kazancını hesaplar.
 * Herhangi bir kanalda solo etkinse solo olmayan kanallar sıfır kazanç alır.
 * @param mixer Mikser durumu.
 * @param bus Hedef veri yolu kimliği.
 * @param out_gain Başarıda etkin doğrusal kazanç [0..1]. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi ya da sonlu olmayan düzeyde
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_bus_mixer_gain(const MtAudioBusMixer *mixer, MtAudioBus bus,
                                 float *out_gain);

#endif
