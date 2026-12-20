#ifndef MATHOT_EDITOR_LOGIC_H
#define MATHOT_EDITOR_LOGIC_H

#include <mathot/editor_scene.h>
#include <mathot/input.h>
#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file editor_logic.h
 * @brief Kodsuz görsel davranış kuralları, otomatik kayıt ve dışa aktarım.
 */

/** @brief Görsel kural tetikleyici türleri. */
typedef enum {
  MT_TRIGGER_ACTION = 0,    /**< Eylem basışı. */
  MT_TRIGGER_COLLISION = 1, /**< İki nesne teması. */
  MT_TRIGGER_TIMER = 2,     /**< Periyodik zamanlayıcı. */
} MtTriggerKind;

/** @brief Görsel kural etki türleri. */
typedef enum {
  MT_EFFECT_MOVE = 0,           /**< Hedef nesneyi ötele. */
  MT_EFFECT_TOGGLE_VISIBLE = 1, /**< Görünürlüğü ters çevir. */
  MT_EFFECT_ADD_SCORE = 2,      /**< Puan sayacını artır. */
} MtEffectKind;

/** @brief Kod yazmadan tanımlanan tek bir olay-eylem kuralı. */
typedef struct {
  MtTriggerKind trigger; /**< Tetikleyici türü. */
  unsigned action;       /**< MT_TRIGGER_ACTION dizini. */
  uint64_t node_a;       /**< Birinci nesne kimliği. */
  uint64_t node_b;       /**< Temas için ikinci kimlik. */
  uint64_t interval_ns;  /**< Zamanlayıcı aralığı (ns). */
  uint64_t elapsed_ns;   /**< Zamanlayıcı birikimi (ns). */
  MtEffectKind effect;   /**< Uygulanacak etki. */
  uint64_t target_node;  /**< Etkinin hedef nesnesi. */
  MtVec2 delta;          /**< Öteleme miktarı. */
  int64_t score_delta;   /**< Puan artışı. */
} MtBehaviorRule;

/** @brief Kodsuz kural değerlendirme oturumu. */
typedef struct {
  MtBehaviorRule *rules; /**< Kural dizisi. */
  size_t count;          /**< Etkin kural sayısı. */
  int64_t score;         /**< Oyun puan sayacı. */
  uint64_t fired;        /**< Tetiklenen toplam kural. */
} MtRuleContext;

/** @brief Kuralları verilen adım, süre ve sahne üzerinde değerlendirir. */
MtResult mt_editor_rules_step(MtRuleContext *ctx, MtEditorScene *scene,
                              const MtStep *step, uint64_t delta_ns);

/** @brief Sahne için atomik otomatik kayıt (.autosave) dosyası yazar. */
MtResult mt_editor_autosave_write(const MtEditorScene *scene,
                                  const char *scene_path);

/** @brief Varsa otomatik kayıt dosyasından sahneyi kurtarır. */
MtResult mt_editor_autosave_recover(const char *scene_path,
                                    MtEditorScene *out_scene,
                                    bool *out_recovered);

/** @brief Dağıtım için sürümlü proje-sahne manifest dosyası yazar. */
MtResult mt_editor_export_manifest(const MtEditorScene *scene,
                                   const char *manifest_path);

#endif
