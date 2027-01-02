#ifndef MATHOT_MATHOT_H
#define MATHOT_MATHOT_H

#include <mathot/accessibility.h>
#include <mathot/ai_physics2.h>
#include <mathot/animation.h>
#include <mathot/audio_dsp.h>
#include <mathot/behavior.h>
#include <mathot/events.h>
#include <mathot/graphics2.h>
#include <mathot/i18n.h>
#include <mathot/log.h>
#include <mathot/input.h>
#include <mathot/jobs.h>
#include <mathot/math2.h>
#include <mathot/net_replay.h>
#include <mathot/noise.h>
#include <mathot/particles2.h>
#include <mathot/physics2.h>
#include <mathot/pool.h>
#include <mathot/procgen2d.h>
#include <mathot/rng.h>
#include <mathot/runtime2d.h>
#include <mathot/save.h>
#include <mathot/script_vm.h>
#include <mathot/soft2d.h>
#include <mathot/spatial2.h>
#include <mathot/spline.h>
#include <mathot/steering.h>
#include <mathot/tilemap.h>
#include <mathot/timers.h>
#include <mathot/tween.h>
#include <mathot/ui.h>
#include <mathot/world2d.h>
#ifdef MATHOT_HAS_DEBUG
#include <mathot/debug.h>
#endif
#ifdef MATHOT_HAS_FILES
#include <mathot/files.h>
#include <mathot/resources.h>
#include <mathot/scene.h>
#ifdef MATHOT_HAS_AUDIO
#include <mathot/audio.h>
#endif
#endif
#ifdef MATHOT_HAS_GRAPHICS
#include <mathot/renderer.h>
#endif

/** @file mathot.h
 * @brief General C23 interface of the mathot library.
 */

/**
 * @brief Returns the full version of the linked library.
 *
 * Requires no initialization and allocates no memory.
 * @return Read-only, NUL-terminated text valid for the program lifetime.
 * The caller does not free this text. The function does not return an error.
 */
const char *mt_version(void);

#endif
