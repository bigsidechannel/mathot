#ifndef MATHOT_AUDIO_H
#define MATHOT_AUDIO_H
#include <mathot/audio_dsp.h>
#include <mathot/resources.h>

/** @file audio.h
 * @brief 48 kHz stereo ses çıkışı veya aygıtsız PCM üretimi.
 */

/** @brief Uygulamanın tek iş parçacığından yönettiği ses motoru. */
typedef struct MtAudio MtAudio;
/** @brief Tek oynatım kimliği. Sıfır geçersizdir. */
typedef struct {
  uint64_t id; /**< Oynatım kimliği, sıfır geçersiz. */
} MtVoice;
/** @brief Doğrusal [0,1] ses düzeyi ve sona gelince tekrar seçimi. */
typedef struct {
  float volume; /**< Doğrusal ses düzeyi [0,1]. */
  bool loop;    /**< Sonda yeniden başlatma seçimi. */
} MtPlayback;
/** @brief Varsayılan sistem çıkışı veya belleğe karıştırma. */
typedef enum { MT_AUDIO_DEVICE, MT_AUDIO_OFFLINE } MtAudioMode;

/** @brief Depoyu ödünç alan motoru oluşturur. Önce ses motorunu bırak.
 * Başarıda out sahipliği alır. Geçersiz parametre, tahsis veya aygıt
 * hatasında çıktı korunur.
 */
MtResult mt_audio_create(MtResources *resources, MtAudioMode mode,
                         MtAudio **out);
/** @brief Tüm oynatımları durdurur, varlıkları ve motoru bırakır. NULL etkisiz.
 */
void mt_audio_destroy(MtAudio *audio);
/** @brief WAV, FLAC veya MP3 ikili varlığından bağımsız oynatım başlatır.
 * @param audio Yaşayan ses motoru.
 * @param asset Aynı depodaki MT_ASSET_BYTES sahibi. Başarıdan sonra
 * bırakılabilir.
 * @param playback Doğrusal ses düzeyi ve döngü ayarı.
 * @param out Başarıda yeni kimlik. mt_audio_stop veya mt_audio_collect ile
 * bırakılır.
 * @return Başarı veya geçersiz girdi, tahsis, çözücü ya da oynatım hatası.
 * Hatada çıktı ve diğer oynatımlar korunur.
 */
MtResult mt_audio_play(MtAudio *audio, MtAsset asset, MtPlayback playback,
                       MtVoice *out);
/** @brief Geçerli oynatımın düzeyini [0,1] aralığında değiştirir.
 * Hatalı kimlik veya değer MT_ERROR_INVALID_ARGUMENT döndürür, düzeyi korur.
 */
MtResult mt_audio_volume(MtAudio *audio, MtVoice voice, float volume);
/** @brief Belirtilen oynatımı ve varlık başvurusunu bırakır. Geçersiz
 * kimlik MT_ERROR_INVALID_ARGUMENT verir.
 */
MtResult mt_audio_stop(MtAudio *audio, MtVoice voice);
/** @brief Geçerli kimlik çalıyorsa true, bitmiş veya geçersizse false. */
bool mt_audio_playing(const MtAudio *audio, MtVoice voice);
/** @brief Doğal olarak biten oynatımları ve varlıklarını bırakır. NULL etkisiz.
 */
void mt_audio_collect(MtAudio *audio);
/** @brief Aygıtsız motorun karışımını çağıran belleğine yazar.
 * @param audio Yaşayan MT_AUDIO_OFFLINE motoru.
 * @param stereo En az 2 × frames float, sol ve sağ dönüşümlü.
 * @param frames Pozitif PCM kare sayısı. Hız 48000 kare/sn.
 * @return MT_SUCCESS veya geçersiz parametre ya da karıştırıcı hatası.
 * Karıştırıcı hatasında çıktı kısmi olabilir.
 */
MtResult mt_audio_mix(MtAudio *audio, float *stereo, uint32_t frames);

/** @brief Veri yolu, doğrusal ses düzeyi, stereo konum ve döngü ayarları. */
typedef struct {
  MtAudioBus bus; /**< Hedef mikser veri yolu. */
  float volume;   /**< Doğrusal ses düzeyi [0,1]. */
  float pan;      /**< Stereo denge konumu [-1 sol, 0 merkez, +1 sağ]. */
  bool loop;      /**< Sonda yeniden başlatma seçimi. */
} MtVoiceSpec;

/** @brief WAV, FLAC veya MP3 varlığını belirtilen veri yolu ve konumda oynatır.
 * @param audio Yaşayan ses motoru.
 * @param asset Aynı depodaki MT_ASSET_BYTES sahibi. Başarıdan sonra
 * bırakılabilir.
 * @param spec Veri yolu, ses düzeyi, stereo konum ve döngü ayarları.
 * @param out Başarıda yeni oynatım kimliği. Hatada değişmez.
 * @return MT_SUCCESS veya geçersiz girdi, tahsis, çözücü ya da oynatım hatası.
 */
MtResult mt_audio_play_bus(MtAudio *audio, MtAsset asset, MtVoiceSpec spec,
                           MtVoice *out);
/** @brief Geçerli oynatımın stereo denge konumunu [-1,1] aralığında günceller.
 * @param audio Yaşayan ses motoru.
 * @param voice Etkin oynatım kimliği.
 * @param pan Stereo denge konumu [-1 sol, 0 merkez, +1 sağ].
 * @return MT_SUCCESS veya geçersiz kimlik ya da aralık dışında
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_pan(MtAudio *audio, MtVoice voice, float pan);
/** @brief Dinleyici ve kaynak konumuna göre oynatımın zayıflama ve stereo
 * konumunu günceller.
 * @param audio Yaşayan ses motoru.
 * @param voice Etkin oynatım kimliği.
 * @param listener Dinleyici konumu ve sağ eksen yönü.
 * @param source Kaynak konumu ve mesafe parametreleri.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT. Hatada
 * oynatım korunur.
 */
MtResult mt_audio_set_spatial(MtAudio *audio, MtVoice voice,
                              const MtSpatialListener *listener,
                              const MtSpatialSource *source);
/** @brief Motorun çoklu veri yolu mikser durumunu günceller ve tüm etkin
 * oynatımlara uygular.
 * @param audio Yaşayan ses motoru.
 * @param mixer Geçerli düzeylere sahip mikser durumu.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT. Hatada
 * mevcut mikser korunur.
 */
MtResult mt_audio_set_mixer(MtAudio *audio, const MtAudioBusMixer *mixer);
/** @brief Belirtilen veri yolundaki tüm etkin oynatımları durdurur ve varlık
 * başvurularını bırakır.
 * @param audio Yaşayan ses motoru.
 * @param bus Durdurulacak veri yolu kimliği.
 * @return MT_SUCCESS veya geçersiz motor ya da veri yolunda
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_stop_bus(MtAudio *audio, MtAudioBus bus);
/** @brief Tüm etkin oynatımları durdurur ve varlık başvurularını bırakır.
 * NULL etkisizdir.
 * @param audio Ses motoru veya NULL.
 */
void mt_audio_stop_all(MtAudio *audio);
/** @brief Halen canlı olan oynatım sayısını döndürür. NULL için 0.
 * @param audio Ses motoru veya NULL.
 * @return Bağlı listedeki oynatım sayısı.
 */
size_t mt_audio_voice_count(const MtAudio *audio);
#endif
