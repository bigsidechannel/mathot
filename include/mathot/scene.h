#ifndef MATHOT_SCENE_H
#define MATHOT_SCENE_H
#include <mathot/input.h>
#include <mathot/resources.h>

/** @file scene.h
 * @brief Single active scene, fixed-step delivery, and scene-bound ownership.
 */

/** @brief Scene manager used from the main thread. */
typedef struct MtScenes MtScenes;
/** @brief Loading context valid only during the enter call. */
typedef struct MtSceneScope MtSceneScope;

/** @brief Scene defined by the application. Callbacks do not re-enter the
 * manager. Each scene keeps its own mutable state.
 */
typedef struct {
  const char *name; /**< Unique, non-empty UTF-8 name. */
  void *user; /**< Application-managed data passed to callbacks. */
  /** @brief Optional preparation. Returns MT_SUCCESS on success, or the
   * reason on error.
   */
  MtResult (*enter)(MtSceneScope *scope, void *user);
  /** @brief Called for one step. step is valid only for the call. */
  void (*step)(void *user, const MtStep *step);
  /** @brief Also runs on partial preparation. Releases application resources.
   * Scene-bound assets are released by the manager after this call.
   */
  void (*leave)(void *user);
} MtScene;

/** @brief Creates a manager with no active scene.
 * @param resources Asset store that outlives the manager.
 * @param scenes Immutable definition array valid for the manager's lifetime,
 * with names, data, and functions. Only the step function is required.
 * @param count Positive scene count.
 * @param out Takes the manager on success. Released with mt_scenes_destroy.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 * On error the output is unchanged.
 */
MtResult mt_scenes_create(MtResources *resources, const MtScene *scenes,
                          size_t count, MtScenes **out);
/** @brief Leaves the active scene and releases assets and the manager.
 * NULL and requests from inside a callback are no-ops.
 */
void mt_scenes_destroy(MtScenes *scenes);
/** @brief Borrows the name of the active scene from its definition.
 * Returns NULL if there is no manager or active scene.
 */
const char *mt_scenes_active(const MtScenes *scenes);
/** @brief Selects the scene by name valid for the call. The same name is a
 * no-op.
 * Prepares the new scene first. On an invalid name, re-entry, or preparation
 * error the previous scene stays active. Success returns MT_SUCCESS.
 */
MtResult mt_scenes_switch(MtScenes *scenes, const char *name);
/** @brief Delivers a single input step only to the active scene.
 * @param scenes Manager with an active scene, outside a callback.
 * @param step Step borrowed for the call. Its end time is positive in
 * nanoseconds and strictly increases across transitions.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid state. An
 * invalid step is not delivered to the scene and time does not advance.
 */
MtResult mt_scenes_step(MtScenes *scenes, const MtStep *step);
/** @brief Acquires an asset for the scene. The manager owns it.
 * @param scope Context passed in the enter call.
 * @param path Logical UTF-8 path valid during loading.
 * @param kind Binary content or image.
 * @param out Borrowed identifier on success until the end of leave. Do not
 * release manually.
 * @return MT_SUCCESS or an input, allocation, read, or decode error. An error
 * preserves previous acquisitions and the output.
 */
MtResult mt_scene_acquire(MtSceneScope *scope, const char *path,
                          MtAssetKind kind, MtAsset *out);
#endif
