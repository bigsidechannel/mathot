#ifndef MATHOT_MATHOT_H
#define MATHOT_MATHOT_H

#include <mathot/accessibility.h>
#include <mathot/ai_physics2.h>
#include <mathot/animation.h>
#include <mathot/audio_dsp.h>
#include <mathot/behavior.h>
#include <mathot/editor_app.h>
#include <mathot/editor_logic.h>
#include <mathot/editor_project.h>
#include <mathot/editor_runtime.h>
#include <mathot/editor_scene.h>
#include <mathot/editor_tools.h>
#include <mathot/events.h>
#include <mathot/gltf_mesh.h>
#include <mathot/graphics2_adv.h>
#include <mathot/i18n.h>
#include <mathot/log.h>
#include <mathot/input.h>
#include <mathot/jobs.h>
#include <mathot/math2.h>
#include <mathot/math3.h>
#include <mathot/net_replay.h>
#include <mathot/noise.h>
#include <mathot/particles2.h>
#include <mathot/physics2.h>
#include <mathot/physics2_ext.h>
#include <mathot/physics3.h>
#include <mathot/pool.h>
#include <mathot/render3.h>
#include <mathot/rng.h>
#include <mathot/save.h>
#include <mathot/scene3.h>
#include <mathot/script_vm.h>
#include <mathot/spatial2.h>
#include <mathot/spline.h>
#include <mathot/steering.h>
#include <mathot/tilemap.h>
#include <mathot/timers.h>
#include <mathot/tween.h>
#include <mathot/ui.h>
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
 * @brief mathot kütüphanesinin genel C23 arayüzü.
 */

/**
 * @brief Bağlanan kütüphanenin tam sürümünü döndürür.
 *
 * Başlatma gerektirmez ve bellek ayırmaz.
 * @return Program boyunca geçerli, salt okunur ve sıfır sonlandırmalı metin.
 * Çağıran bu metni serbest bırakmaz. İşlev hata döndürmez.
 */
const char *mt_version(void);

#endif
