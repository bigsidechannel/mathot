#ifndef MATHOT_NET_REPLAY_H
#define MATHOT_NET_REPLAY_H

#include <mathot/input.h>
#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file net_replay.h
 * @brief Deterministic input replay and lossy/latent network synchronization.
 */

/** @brief Replay log. */
typedef struct {
  uint64_t seed;      /**< Initial seed. */
  MtKeyEvent *events; /**< Timestamped input array. */
  size_t count;       /**< Number of active events. */
  size_t capacity;    /**< Allocated capacity. */
} MtReplayLog;

/** @brief State snapshot carried between client and server. */
typedef struct {
  uint64_t tick;   /**< Simulation step number. */
  MtVec2 position; /**< World position. */
  MtVec2 velocity; /**< World velocity. */
} MtNetSnapshot;

/** @brief Deterministic network channel with queueing, latency, and loss
 * simulation. */
typedef struct MtNetSim MtNetSim;

/** @brief Network simulator parameters. */
typedef struct {
  uint64_t latency_ns; /**< Constant delivery latency (ns). */
  uint32_t drop_every; /**< Drops every Nth packet (0 = lossless). */
} MtNetSimConfig;

/** @brief Initializes an empty replay log. */
void mt_replay_init(MtReplayLog *log, uint64_t seed);

/** @brief Frees the log memory. NULL is a no-op. */
void mt_replay_free(MtReplayLog *log);

/** @brief Records an input event in time order. */
MtResult mt_replay_push(MtReplayLog *log, MtKeyEvent event);

/** @brief Writes the log to a versioned text file. */
MtResult mt_replay_save(const MtReplayLog *log, const char *path);

/** @brief Reads and validates a versioned log file. */
MtResult mt_replay_load(const char *path, MtReplayLog *out);

/** @brief Cursor that feeds the replay log into MtInput in time order. */
typedef struct {
  const MtReplayLog *log; /**< Read-only input log being followed. */
  size_t cursor;          /**< Index of the next event to deliver. */
  uint64_t time_ns;       /**< Last delivered time bound (ns). */
} MtReplayPlayer;

/**
 * @brief Produces a field-based FNV-1a digest of the replay log.
 * @param log Log address (returns 0 if NULL).
 * @return 64-bit deterministic FNV-1a digest.
 */
uint64_t mt_replay_hash(const MtReplayLog *log);

/**
 * @brief Initializes the replay player cursor with the given log.
 * @param player Player to initialize.
 * @param log Input log to play back.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid arguments.
 */
MtResult mt_replay_player_init(MtReplayPlayer *player, const MtReplayLog *log);

/**
 * @brief Delivers events up to the given time bound to the MtInput queue.
 * @param player Active replay player.
 * @param input Input queue receiving the events.
 * @param up_to_ns Inclusive time upper bound (ns, cannot go backwards).
 * @param out_pushed Optionally receives the number of delivered events.
 * @return MT_SUCCESS or an error code.
 */
MtResult mt_replay_player_feed(MtReplayPlayer *player, MtInput *input,
                               uint64_t up_to_ns, size_t *out_pushed);

/**
 * @brief Reports whether all events in the log have been delivered.
 * @param player Player to check.
 * @return True if all events are consumed, false otherwise.
 */
bool mt_replay_player_done(const MtReplayPlayer *player);

/** @brief Interpolates position between two snapshots at ratio t in [0,1]. */
MtResult mt_net_interpolate(MtNetSnapshot a, MtNetSnapshot b, float alpha,
                            MtVec2 *out_pos);

/** @brief Creates a deterministic network simulator. */
MtResult mt_netsim_create(MtNetSimConfig config, MtNetSim **out);

/** @brief Frees the network simulator. NULL is a no-op. */
void mt_netsim_destroy(MtNetSim *sim);

/** @brief Queues a snapshot at the given send time. */
MtResult mt_netsim_send(MtNetSim *sim, uint64_t send_time_ns,
                        MtNetSnapshot snap);

/** @brief Reads the next snapshot whose delivery time has arrived. */
bool mt_netsim_recv(MtNetSim *sim, uint64_t now_ns, MtNetSnapshot *out);

#endif
