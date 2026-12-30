#ifndef MATHOT_NET_REPLAY_H
#define MATHOT_NET_REPLAY_H

#include <mathot/input.h>
#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file net_replay.h
 * @brief Deterministik girdi tekrar oynatma ve kayıplı/gecikmeli ağ eşitleme.
 */

/** @brief Tekrar oynatma günlüğü. */
typedef struct {
  uint64_t seed;      /**< Başlangıç tohumu. */
  MtKeyEvent *events; /**< Zaman damgalı girdi dizisi. */
  size_t count;       /**< Etkin olay sayısı. */
  size_t capacity;    /**< Ayrılmış kapasite. */
} MtReplayLog;

/** @brief İstemci/sunucu arasında taşınan durum anlık görüntüsü. */
typedef struct {
  uint64_t tick;   /**< Simülasyon adım numarası. */
  MtVec2 position; /**< Dünya konumu. */
  MtVec2 velocity; /**< Dünya hızı. */
} MtNetSnapshot;

/** @brief Kuyruklu, gecikme ve kayıp simülasyonlu deterministik ağ kanalı. */
typedef struct MtNetSim MtNetSim;

/** @brief Ağ simülatörü parametreleri. */
typedef struct {
  uint64_t latency_ns; /**< Sabit teslim gecikmesi (ns). */
  uint32_t drop_every; /**< Her N paketten biri düşer (0 = kayıpsız). */
} MtNetSimConfig;

/** @brief Boş tekrar oynatma günlüğü başlatır. */
void mt_replay_init(MtReplayLog *log, uint64_t seed);

/** @brief Günlük belleğini serbest bırakır. NULL etkisiz. */
void mt_replay_free(MtReplayLog *log);

/** @brief Zaman sırasıyla girdi olayı kaydeder. */
MtResult mt_replay_push(MtReplayLog *log, MtKeyEvent event);

/** @brief Günlüğü sürümlü metin dosyasına yazar. */
MtResult mt_replay_save(const MtReplayLog *log, const char *path);

/** @brief Sürümlü günlük dosyasını okuyup doğrular. */
MtResult mt_replay_load(const char *path, MtReplayLog *out);

/** @brief Tekrar oynatma günlüğünü zaman sırasıyla MtInput'a besleyen imleç. */
typedef struct {
  const MtReplayLog *log; /**< İzlenen salt okunur girdi günlüğü. */
  size_t cursor;          /**< Sıradaki gönderilecek olay dizini. */
  uint64_t time_ns;       /**< Beslenen son zaman sınırı (ns). */
} MtReplayPlayer;

/**
 * @brief Tekrar oynatma günlüğünün alan bazlı FNV-1a özetini üretir.
 * @param log Günlük adresi (NULL ise 0 döner).
 * @return 64 bit deterministik FNV-1a özeti.
 */
uint64_t mt_replay_hash(const MtReplayLog *log);

/**
 * @brief Tekrar oynatıcı imlecini verilen günlükle başlatır.
 * @param player Başlatılacak oynatıcı.
 * @param log Oynatılacak girdi günlüğü.
 * @return MT_SUCCESS veya geçersiz argümanda MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_replay_player_init(MtReplayPlayer *player, const MtReplayLog *log);

/**
 * @brief Verilen zaman sınırına kadar olan olayları MtInput kuyruğuna iletir.
 * @param player Etkin tekrar oynatıcı.
 * @param input Olayların aktarılacağı girdi kuyruğu.
 * @param up_to_ns Kapsayıcı zaman üst sınırı (ns, geri gidemez).
 * @param out_pushed İsteğe bağlı olarak iletilen olay sayısını alır.
 * @return MT_SUCCESS veya hata kodu.
 */
MtResult mt_replay_player_feed(MtReplayPlayer *player, MtInput *input,
                               uint64_t up_to_ns, size_t *out_pushed);

/**
 * @brief Günlükteki tüm olayların iletilip iletilmediğini bildirir.
 * @param player Denetlenecek oynatıcı.
 * @return Tüm olaylar tüketildiyse true, aksi halde false.
 */
bool mt_replay_player_done(const MtReplayPlayer *player);

/** @brief İki anlık görüntü arasında t in [0,1] oranında konum ara değerler. */
MtResult mt_net_interpolate(MtNetSnapshot a, MtNetSnapshot b, float alpha,
                            MtVec2 *out_pos);

/** @brief Deterministik ağ simülatörü oluşturur. */
MtResult mt_netsim_create(MtNetSimConfig config, MtNetSim **out);

/** @brief Ağ simülatörünü serbest bırakır. NULL etkisiz. */
void mt_netsim_destroy(MtNetSim *sim);

/** @brief Anlık görüntüyü verilen gönderim zamanında kuyruğa koyar. */
MtResult mt_netsim_send(MtNetSim *sim, uint64_t send_time_ns,
                        MtNetSnapshot snap);

/** @brief Teslim zamanı gelmiş bir sonraki anlık görüntüyü okur. */
bool mt_netsim_recv(MtNetSim *sim, uint64_t now_ns, MtNetSnapshot *out);

#endif
