#include <math.h>
#include <mathot/net_replay.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NET_QUEUE_CAP = 256 };

static bool snapshot_finite(MtNetSnapshot snap) {
  return isfinite(snap.position.x) && isfinite(snap.position.y) &&
         isfinite(snap.velocity.x) && isfinite(snap.velocity.y);
}

void mt_replay_init(MtReplayLog *log, uint64_t seed) {
  if (log == NULL)
    return;
  *log = (MtReplayLog){.seed = seed};
}

void mt_replay_free(MtReplayLog *log) {
  if (log == NULL)
    return;
  free(log->events);
  *log = (MtReplayLog){0};
}

MtResult mt_replay_push(MtReplayLog *log, MtKeyEvent event) {
  if (log == NULL || event.key == 0 || log->count > log->capacity ||
      (log->capacity > 0U && log->events == NULL))
    return MT_ERROR_INVALID_ARGUMENT;
  if (log->count > 0 && log->events[log->count - 1].time_ns > event.time_ns)
    return MT_ERROR_INVALID_ARGUMENT;
  if (log->count == log->capacity) {
    const size_t next = log->capacity == 0 ? 32 : log->capacity * 2;
    if (next < log->capacity || next > SIZE_MAX / sizeof(MtKeyEvent))
      return MT_ERROR_OUT_OF_MEMORY;
    MtKeyEvent *grown = realloc(log->events, next * sizeof(MtKeyEvent));
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    log->events = grown;
    log->capacity = next;
  }
  log->events[log->count++] = event;
  return MT_SUCCESS;
}

MtResult mt_replay_save(const MtReplayLog *log, const char *path) {
  if (log == NULL || path == NULL || path[0] == '\0' ||
      (log->count > 0U && log->events == NULL))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0; i < log->count; ++i) {
    if (log->events[i].key == 0 ||
        (i > 0U && log->events[i].time_ns < log->events[i - 1U].time_ns)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  FILE *fp = fopen(path, "wb");
  if (fp == NULL)
    return MT_ERROR_IO;
  static const uint8_t magic[8] = {'M', 'T', 'R', 'P', 'L', 'Y', 'v', '1'};
  const uint64_t count = (uint64_t)log->count;
  bool ok = fwrite(magic, 1, 8, fp) == 8 &&
            fwrite(&log->seed, sizeof(uint64_t), 1, fp) == 1 &&
            fwrite(&count, sizeof(uint64_t), 1, fp) == 1;
  if (ok && log->count > 0)
    ok = fwrite(log->events, sizeof(MtKeyEvent), log->count, fp) == log->count;
  const int closed = fclose(fp);
  return (ok && closed == 0) ? MT_SUCCESS : MT_ERROR_IO;
}

MtResult mt_replay_load(const char *path, MtReplayLog *out) {
  if (path == NULL || path[0] == '\0' || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  FILE *fp = fopen(path, "rb");
  if (fp == NULL)
    return MT_ERROR_IO;
  uint8_t magic[8] = {0};
  uint64_t seed = 0;
  uint64_t count = 0;
  static const uint8_t expected[8] = {'M', 'T', 'R', 'P', 'L', 'Y', 'v', '1'};
  if (fread(magic, 1, 8, fp) != 8 || memcmp(magic, expected, 8) != 0 ||
      fread(&seed, sizeof(uint64_t), 1, fp) != 1 ||
      fread(&count, sizeof(uint64_t), 1, fp) != 1 || count > 1000000ULL) {
    (void)fclose(fp);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtReplayLog loaded = {0};
  mt_replay_init(&loaded, seed);
  if (count > 0) {
    loaded.events = calloc((size_t)count, sizeof(MtKeyEvent));
    if (loaded.events == NULL) {
      (void)fclose(fp);
      return MT_ERROR_OUT_OF_MEMORY;
    }
    if (fread(loaded.events, sizeof(MtKeyEvent), (size_t)count, fp) !=
        (size_t)count) {
      mt_replay_free(&loaded);
      (void)fclose(fp);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    for (size_t i = 0; i < (size_t)count; ++i) {
      if (loaded.events[i].key == 0 ||
          (i > 0U &&
           loaded.events[i].time_ns < loaded.events[i - 1U].time_ns)) {
        mt_replay_free(&loaded);
        (void)fclose(fp);
        return MT_ERROR_INVALID_ARGUMENT;
      }
    }
    loaded.count = (size_t)count;
    loaded.capacity = (size_t)count;
  }
  const int trailing = fgetc(fp);
  (void)fclose(fp);
  if (trailing != EOF) {
    mt_replay_free(&loaded);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  mt_replay_free(out);
  *out = loaded;
  return MT_SUCCESS;
}

static uint64_t replay_fnv_bytes(uint64_t hash, const void *data, size_t len) {
  const unsigned char *bytes = (const unsigned char *)data;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)bytes[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

uint64_t mt_replay_hash(const MtReplayLog *log) {
  if (log == NULL || (log->count > 0U && log->events == NULL))
    return 0ULL;
  uint64_t hash = 14695981039346656037ULL;
  const uint64_t count = (uint64_t)log->count;
  hash = replay_fnv_bytes(hash, &log->seed, sizeof(log->seed));
  hash = replay_fnv_bytes(hash, &count, sizeof(count));
  for (size_t i = 0; i < log->count; ++i) {
    const MtKeyEvent ev = log->events[i];
    const uint8_t down = ev.down ? 1U : 0U;
    hash = replay_fnv_bytes(hash, &ev.time_ns, sizeof(ev.time_ns));
    hash = replay_fnv_bytes(hash, &ev.key, sizeof(ev.key));
    hash = replay_fnv_bytes(hash, &down, sizeof(down));
  }
  return hash;
}

MtResult mt_replay_player_init(MtReplayPlayer *player, const MtReplayLog *log) {
  if (player == NULL || log == NULL ||
      (log->count > 0U && log->events == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *player = (MtReplayPlayer){.log = log, .cursor = 0U, .time_ns = 0ULL};
  return MT_SUCCESS;
}

MtResult mt_replay_player_feed(MtReplayPlayer *player, MtInput *input,
                               uint64_t up_to_ns, size_t *out_pushed) {
  if (player == NULL || player->log == NULL || input == NULL ||
      (player->log->count > 0U && player->log->events == NULL) ||
      player->cursor > player->log->count || up_to_ns < player->time_ns) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t pushed = 0U;
  while (player->cursor < player->log->count &&
         player->log->events[player->cursor].time_ns <= up_to_ns) {
    const MtResult res =
        mt_input_push(input, player->log->events[player->cursor]);
    if (res != MT_SUCCESS)
      return res;
    ++player->cursor;
    ++pushed;
  }
  player->time_ns = up_to_ns;
  if (out_pushed != NULL)
    *out_pushed = pushed;
  return MT_SUCCESS;
}

bool mt_replay_player_done(const MtReplayPlayer *player) {
  return player == NULL || player->log == NULL ||
         player->cursor >= player->log->count;
}

MtResult mt_net_interpolate(MtNetSnapshot a, MtNetSnapshot b, float alpha,
                            MtVec2 *out_pos) {
  if (out_pos == NULL || !isfinite(alpha) || alpha < 0.0f || alpha > 1.0f ||
      !isfinite(a.position.x) || !isfinite(a.position.y) ||
      !isfinite(b.position.x) || !isfinite(b.position.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double inv = 1.0 - (double)alpha;
  const float xf = (float)(((double)a.position.x * inv) +
                           ((double)b.position.x * (double)alpha));
  const float yf = (float)(((double)a.position.y * inv) +
                           ((double)b.position.y * (double)alpha));
  if (!isfinite(xf) || !isfinite(yf)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_pos = (MtVec2){xf, yf};
  return MT_SUCCESS;
}

typedef struct {
  uint64_t deliver_ns;
  MtNetSnapshot snap;
} QueuedPacket;

struct MtNetSim {
  MtNetSimConfig config;
  QueuedPacket queue[NET_QUEUE_CAP];
  size_t head;
  size_t count;
  uint64_t sent_seq;
};

MtResult mt_netsim_create(MtNetSimConfig config, MtNetSim **out) {
  if (out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  MtNetSim *sim = calloc(1, sizeof(*sim));
  if (sim == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  sim->config = config;
  *out = sim;
  return MT_SUCCESS;
}

void mt_netsim_destroy(MtNetSim *sim) { free(sim); }

MtResult mt_netsim_send(MtNetSim *sim, uint64_t send_time_ns,
                        MtNetSnapshot snap) {
  if (sim == NULL || !snapshot_finite(snap) ||
      send_time_ns > (UINT64_MAX - sim->config.latency_ns)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint64_t next_seq = sim->sent_seq + 1ULL;
  if (sim->config.drop_every > 0 &&
      (next_seq % (uint64_t)sim->config.drop_every) == 0) {
    sim->sent_seq = next_seq;
    return MT_SUCCESS;
  }
  if (sim->count >= NET_QUEUE_CAP)
    return MT_ERROR_OUT_OF_MEMORY;
  sim->sent_seq = next_seq;
  const size_t tail = (sim->head + sim->count) % NET_QUEUE_CAP;
  sim->queue[tail] = (QueuedPacket){
      .deliver_ns = send_time_ns + sim->config.latency_ns,
      .snap = snap,
  };
  ++sim->count;
  return MT_SUCCESS;
}

bool mt_netsim_recv(MtNetSim *sim, uint64_t now_ns, MtNetSnapshot *out) {
  if (sim == NULL || out == NULL || sim->count == 0)
    return false;
  if (sim->queue[sim->head].deliver_ns > now_ns)
    return false;
  *out = sim->queue[sim->head].snap;
  sim->head = (sim->head + 1) % NET_QUEUE_CAP;
  --sim->count;
  return true;
}
