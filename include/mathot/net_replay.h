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
