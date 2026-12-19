#ifndef MATHOT_AUDIO_H
#define MATHOT_AUDIO_H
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
#endif
