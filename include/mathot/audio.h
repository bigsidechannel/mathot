#ifndef MATHOT_AUDIO_H
#define MATHOT_AUDIO_H
#include <mathot/audio_dsp.h>
#include <mathot/resources.h>

/** @file audio.h
 * @brief 48 kHz stereo audio output or device-less PCM generation.
 */

/** @brief Audio engine managed from the application's single thread. */
typedef struct MtAudio MtAudio;
/** @brief Single playback identifier. Zero is invalid. */
typedef struct {
  uint64_t id; /**< Playback identifier, zero is invalid. */
} MtVoice;
/** @brief Linear [0,1] volume and restart-on-end choice. */
typedef struct {
  float volume; /**< Linear volume [0,1]. */
  bool loop;    /**< Restart at the end choice. */
} MtPlayback;
/** @brief Default system output or mixing into memory. */
typedef enum { MT_AUDIO_DEVICE, MT_AUDIO_OFFLINE } MtAudioMode;

/** @brief Creates an engine that borrows the store. Release the audio engine
 * first. On success out takes ownership. On invalid parameter, allocation, or
 * device error the output is preserved.
 */
MtResult mt_audio_create(MtResources *resources, MtAudioMode mode,
                         MtAudio **out);
/** @brief Stops all playbacks and releases assets and the engine. NULL is a
 * no-op.
 */
void mt_audio_destroy(MtAudio *audio);
/** @brief Starts an independent playback from a WAV, FLAC, or MP3 binary
 * asset.
 * @param audio Live audio engine.
 * @param asset MT_ASSET_BYTES owner in the same store. May be released after
 * success.
 * @param playback Linear volume and loop settings.
 * @param out New identifier on success. Released with mt_audio_stop or
 * mt_audio_collect.
 * @return Success or an invalid input, allocation, decoder, or playback
 * error. On error the output and other playbacks are preserved.
 */
MtResult mt_audio_play(MtAudio *audio, MtAsset asset, MtPlayback playback,
                       MtVoice *out);
/** @brief Changes the level of a valid playback within [0,1].
 * An invalid identifier or value returns MT_ERROR_INVALID_ARGUMENT and
 * preserves the level.
 */
MtResult mt_audio_volume(MtAudio *audio, MtVoice voice, float volume);
/** @brief Releases the specified playback and asset reference. An invalid
 * identifier returns MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_audio_stop(MtAudio *audio, MtVoice voice);
/** @brief True if a valid identifier is playing, false if finished or
 * invalid. */
bool mt_audio_playing(const MtAudio *audio, MtVoice voice);
/** @brief Releases playbacks that ended naturally and their assets. NULL is a
 * no-op.
 */
void mt_audio_collect(MtAudio *audio);
/** @brief Writes the device-less engine's mix into caller memory.
 * @param audio Live MT_AUDIO_OFFLINE engine.
 * @param stereo At least 2 × frames floats, left and right interleaved.
 * @param frames Positive PCM frame count. Rate is 48000 frames/s.
 * @return MT_SUCCESS or an invalid parameter or mixer error. On a mixer error
 * the output may be partial.
 */
MtResult mt_audio_mix(MtAudio *audio, float *stereo, uint32_t frames);

/** @brief Bus, linear volume, stereo position, and loop settings. */
typedef struct {
  MtAudioBus bus; /**< Target mixer bus. */
  float volume;   /**< Linear volume [0,1]. */
  float pan;      /**< Stereo balance position [-1 left, 0 center, +1 right]. */
  bool loop;      /**< Restart at the end choice. */
} MtVoiceSpec;

/** @brief Plays a WAV, FLAC, or MP3 asset on the specified bus and position.
 * @param audio Live audio engine.
 * @param asset MT_ASSET_BYTES owner in the same store. May be released after
 * success.
 * @param spec Bus, volume, stereo position, and loop settings.
 * @param out New playback identifier on success. Unchanged on error.
 * @return MT_SUCCESS or an invalid input, allocation, decoder, or playback
 * error.
 */
MtResult mt_audio_play_bus(MtAudio *audio, MtAsset asset, MtVoiceSpec spec,
                           MtVoice *out);
/** @brief Updates the stereo balance position of a valid playback within
 * [-1,1].
 * @param audio Live audio engine.
 * @param voice Active playback identifier.
 * @param pan Stereo balance position [-1 left, 0 center, +1 right].
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid identifier or
 * out-of-range value.
 */
MtResult mt_audio_pan(MtAudio *audio, MtVoice voice, float pan);
/** @brief Updates the playback's attenuation and stereo position from the
 * listener and source positions.
 * @param audio Live audio engine.
 * @param voice Active playback identifier.
 * @param listener Listener position and right-axis direction.
 * @param source Source position and distance parameters.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input. On error
 * the playback is preserved.
 */
MtResult mt_audio_set_spatial(MtAudio *audio, MtVoice voice,
                              const MtSpatialListener *listener,
                              const MtSpatialSource *source);
/** @brief Updates the engine's multi-bus mixer state and applies it to all
 * active playbacks.
 * @param audio Live audio engine.
 * @param mixer Mixer state with valid levels.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input. On error
 * the current mixer is preserved.
 */
MtResult mt_audio_set_mixer(MtAudio *audio, const MtAudioBusMixer *mixer);
/** @brief Stops all active playbacks on the specified bus and releases their
 * asset references.
 * @param audio Live audio engine.
 * @param bus Bus identifier to stop.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid engine or
 * bus.
 */
MtResult mt_audio_stop_bus(MtAudio *audio, MtAudioBus bus);
/** @brief Stops all active playbacks and releases their asset references.
 * NULL is a no-op.
 * @param audio Audio engine or NULL.
 */
void mt_audio_stop_all(MtAudio *audio);
/** @brief Returns the number of playbacks still alive. 0 for NULL.
 * @param audio Audio engine or NULL.
 * @return Number of playbacks in the linked list.
 */
size_t mt_audio_voice_count(const MtAudio *audio);
#endif
