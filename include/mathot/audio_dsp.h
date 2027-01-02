#ifndef MATHOT_AUDIO_DSP_H
#define MATHOT_AUDIO_DSP_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file audio_dsp.h
 * @brief 2D spatial audio attenuation/panning, mixer bus gain, and
 * single-pole low-pass DSP filter.
 */

/** @brief Mixer audio bus identifiers. */
typedef enum {
  MT_AUDIO_BUS_MUSIC = 0, /**< Music channel. */
  MT_AUDIO_BUS_SFX = 1,   /**< Sound effects channel. */
  MT_AUDIO_BUS_VOICE = 2  /**< Speech/dialogue channel. */
} MtAudioBus;

/** @brief 2D listener position and right-axis direction. */
typedef struct {
  MtVec2 position; /**< Listener position. */
  MtVec2 right;    /**< Listener right direction vector. */
} MtSpatialListener;

/** @brief Spatial audio source parameters. */
typedef struct {
  MtVec2 position; /**< Source position. */
  float ref_dist;  /**< Full-volume distance (> 0). */
  float max_dist;  /**< Maximum audible distance (> ref_dist). */
  float rolloff;   /**< Distance attenuation coefficient (>= 0). */
} MtSpatialSource;

/** @brief Computed stereo left/right gain and distance attenuation. */
typedef struct {
  float left;        /**< Left channel gain [0..1]. */
  float right;       /**< Right channel gain [0..1]. */
  float attenuation; /**< Distance attenuation factor [0..1]. */
} MtStereoGains;

/** @brief Mixer state holding master and sub-channel audio levels. */
typedef struct {
  float master; /**< Master gain [0..1]. */
  float music;  /**< Music channel [0..1]. */
  float sfx;    /**< Effects channel [0..1]. */
  float voice;  /**< Speech channel [0..1]. */
  bool muted;   /**< Whether all audio is muted. */
} MtAudioMixer;

/** @brief Single-pole low-pass filter setup parameters. */
typedef struct {
  float cutoff_hz;      /**< Cutoff frequency (Hz, > 0). */
  float sample_rate_hz; /**< Sample rate (Hz, > 0). */
} MtLowpassSpec;

/** @brief Single-pole low-pass DSP filter state. */
typedef struct {
  float alpha; /**< Smoothing coefficient (0..1]. */
  float state; /**< Previous sample value. */
} MtLowpassFilter;

/**
 * @brief Computes stereo gains from listener and source positions.
 * @param listener Listener definition.
 * @param source Source definition.
 * @param out Computed left/right gains.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_audio_spatial_gains(const MtSpatialListener *listener,
                                const MtSpatialSource *source,
                                MtStereoGains *out);

/**
 * @brief Computes the effective linear gain of the specified mixer channel.
 * @param mixer Mixer state.
 * @param bus Target channel.
 * @param out_gain Effective gain [0..1].
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_audio_mixer_gain(const MtAudioMixer *mixer, MtAudioBus bus,
                             float *out_gain);

/**
 * @brief Initializes the single-pole low-pass DSP filter.
 * @param spec Cutoff frequency and sample rate.
 * @param out Filter to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid frequency.
 */
MtResult mt_dsp_lowpass_init(MtLowpassSpec spec, MtLowpassFilter *out);

/**
 * @brief Applies the low-pass filter in place to a mono floating-point sample
 * array.
 * @param filter Active filter state.
 * @param samples Sample array to process.
 * @param count Number of samples.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on NULL input.
 */
MtResult mt_dsp_lowpass_apply(MtLowpassFilter *filter, float *samples,
                              size_t count);

/** @brief Number of channels supported by the multi-bus mixer. */
enum { MT_AUDIO_BUS_COUNT = 3 };

/** @brief Level, mute, and solo state of a single mixer bus. */
typedef struct {
  float volume; /**< Channel volume [0..1]. */
  bool muted;   /**< Whether the channel is muted. */
  bool solo;    /**< Whether the channel is soloed. */
} MtAudioBusState;

/** @brief Multi-bus audio mixer state with solo and mute support. */
typedef struct {
  float master; /**< Master gain [0..1]. */
  bool muted;   /**< Whether all channels are muted. */
  MtAudioBusState
      buses[MT_AUDIO_BUS_COUNT]; /**< Channel states indexed by MT_AUDIO_BUS_*. */
} MtAudioBusMixer;

/**
 * @brief Returns the default unmuted multi-bus audio mixer.
 * @return Mixer with master and all sub-channels at 1.0, mute and solo off.
 */
MtAudioBusMixer mt_audio_bus_mixer_default(void);

/**
 * @brief Computes the effective linear gain of the specified channel under
 * mute and solo rules.
 * If any channel is soloed, non-solo channels receive zero gain.
 * @param mixer Mixer state.
 * @param bus Target bus identifier.
 * @param out_gain Effective linear gain [0..1] on success. Unchanged on
 * error.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input or
 * non-finite level.
 */
MtResult mt_audio_bus_mixer_gain(const MtAudioBusMixer *mixer, MtAudioBus bus,
                                 float *out_gain);

#endif
