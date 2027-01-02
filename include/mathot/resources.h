#ifndef MATHOT_RESOURCES_H
#define MATHOT_RESOURCES_H
#include <mathot/files.h>
#include <mathot/image.h>

/** @file resources.h
 * @brief Synchronous and asynchronous asset store.
 */

/** @brief Holds loaded content and ownership records. */
typedef struct MtResources MtResources;
/** @brief Single ownership right. A value copy does not create a new owner. */
typedef struct {
  uint64_t id; /**< Owner identifier, zero is invalid. */
} MtAsset;
/** @brief Background loading job. Zero is invalid. */
typedef struct {
  uint64_t id; /**< Job identifier, zero is invalid. */
} MtAssetJob;
/** @brief Binary and decoded forms of the same path are separate resources. */
typedef enum { MT_ASSET_BYTES, MT_ASSET_IMAGE } MtAssetKind;
/** @brief State of an asynchronous loading job. */
typedef enum {
  MT_JOB_PENDING = 0,   /**< Running in the background. */
  MT_JOB_READY = 1,     /**< Completed, asset ready. */
  MT_JOB_FAILED = 2,    /**< Read or decode failed. */
  MT_JOB_CANCELLED = 3, /**< Cancelled. */
} MtJobState;
/** @brief Load, release, reload, and CPU memory counters. */
typedef struct {
  uint64_t loaded;      /**< Initial load count. */
  uint64_t released;    /**< Last-owner release count. */
  uint64_t reloaded;    /**< Successful reload count. */
  size_t current_bytes; /**< Total active bytes in the store. */
  size_t peak_bytes;    /**< Peak stored bytes. */
} MtResourceStats;

/** @brief Borrows a live file root. On success out takes a new store.
 * NULL or allocation failure leaves the output unchanged. Release with
 * mt_resources_destroy.
 */
MtResult mt_resources_create(const MtVfs *files, MtResources **out);
/** @brief Releases the store and all owners. Close attached players first.
 * NULL is a no-op.
 */
void mt_resources_destroy(MtResources *resources);
/** @brief Shares data matching the logical path and kind.
 * @param resources Live store.
 * @param path Logical UTF-8 path valid for the call.
 * @param kind Binary content or PNG/JPEG.
 * @param out Separate owner identifier on success. Release with
 * mt_asset_release.
 * @return MT_SUCCESS or an input, allocation, read, or decode error. On
 * failure the previous data and output are preserved.
 */
MtResult mt_asset_acquire(MtResources *resources, const char *path,
                          MtAssetKind kind, MtAsset *out);
/** @brief Creates a new owner from a valid owner. An error preserves the
 * output. On success the out identifier must be released separately.
 */
MtResult mt_asset_retain(MtResources *resources, MtAsset asset, MtAsset *out);
/** @brief Drops the owner. Data is released with the last owner. An invalid
 * identifier returns MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_asset_release(MtResources *resources, MtAsset asset);
/** @brief Borrows a valid image read-only. NULL for a wrong type or
 * identifier. Pixel lifetime ends with a successful reload or owner release.
 */
const MtImage *mt_asset_image(const MtResources *resources, MtAsset asset);
/** @brief Borrows valid binary content read-only for as long as the owner
 * lives. NULL for an invalid type or identifier.
 */
const MtBlob *mt_asset_bytes(const MtResources *resources, MtAsset asset);
/** @brief Checks all images for changes. Does not release the old image
 * before decoding the new one. Updates successful files and returns the first
 * error or MT_SUCCESS. Binary assets are unchanged.
 */
MtResult mt_resources_refresh(MtResources *resources);
/** @brief Request to relocate the logical path of loaded assets. */
typedef struct {
  const char *old_path; /**< Existing logical UTF-8 path. */
  const char *new_path; /**< New logical UTF-8 path. */
} MtAssetRelocate;

/** @brief Atomically updates the paths of loaded assets whose logical path
 * changed while preserving their identifiers. Returns MT_SUCCESS as a no-op
 * for the same path. An empty/NULL path, missing old_path, or conflicting
 * new_path returns MT_ERROR_INVALID_ARGUMENT and preserves the current paths.
 */
MtResult mt_resources_relocate(MtResources *resources, MtAssetRelocate spec);
/** @brief Returns the current logical UTF-8 path of a live asset owner.
 * Returns NULL for an invalid or released identifier. Lifetime is limited to
 * the owner/relocation.
 */
const char *mt_asset_path(const MtResources *resources, MtAsset asset);
/** @brief Returns whether there is a live cache entry in the store for the
 * given path and kind. Returns false on NULL or invalid input.
 */
bool mt_resources_is_cached(const MtResources *resources, const char *path,
                            MtAssetKind kind);
/** @brief Copy of the counters. All zero for NULL. */
MtResourceStats mt_resources_stats(const MtResources *resources);

/** @brief Starts reading and decoding the asset on a background thread.
 * @param resources Live store.
 * @param path Logical UTF-8 path valid for the call (copied).
 * @param kind Binary content or PNG/JPEG/KTX2.
 * @param out New job identifier on success. Close with poll, wait, or cancel.
 * @return MT_SUCCESS or an invalid input, allocation, or thread error.
 */
MtResult mt_asset_acquire_async(MtResources *resources, const char *path,
                                MtAssetKind kind, MtAssetJob *out);

/** @brief Checks the asynchronous job state without waiting.
 * If the job is complete, transfers the result to the main store and closes
 * the job record.
 * @param resources Live store.
 * @param job Live job identifier.
 * @param state Current job state on success.
 * @param out New owner identifier when the job is ready (unchanged
 * otherwise).
 * @return MT_SUCCESS (PENDING or READY), the job's error code (FAILED), or an
 * invalid input error.
 */
MtResult mt_asset_job_poll(MtResources *resources, MtAssetJob job,
                           MtJobState *state, MtAsset *out);

/** @brief Waits until the asynchronous job finishes and transfers the result
 * to the main store.
 * @param resources Live store.
 * @param job Live job identifier. The job record is closed at the end of the
 * call.
 * @param out New owner identifier on success. An error preserves the output.
 * @return MT_SUCCESS or a read/decode/invalid input error.
 */
MtResult mt_asset_job_wait(MtResources *resources, MtAssetJob job,
                           MtAsset *out);

/** @brief Cancels the asynchronous job, waits for the worker, and releases
 * temporary data.
 * No new asset is added to the store. An invalid identifier returns
 * MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_asset_job_cancel(MtResources *resources, MtAssetJob job);
#endif
