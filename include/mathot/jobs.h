#ifndef MATHOT_JOBS_H
#define MATHOT_JOBS_H

#include <mathot/log.h>
#include <stddef.h>

/** @file jobs.h
 * @brief Single-worker, bounded job queue that preserves acceptance order.
 */

/** @brief Opaque queue type destroyed once by its owner. */
typedef struct MtJobQueue MtJobQueue;

/**
 * @brief Called on the worker outside the lock. Should return normally.
 * @param context Caller-owned context valid until the job finishes. May be
 * NULL.
 */
typedef void (*MtJobFn)(void *context);

/**
 * @brief Creates an empty queue and a single worker that consumes it.
 * @param capacity Number of jobs that can wait excluding the running job.
 * Must be positive.
 * @param out Queue handed to its owner on success. Unchanged on error.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on zero or overflowing
 * capacity or NULL output, MT_ERROR_OUT_OF_MEMORY when out of memory,
 * MT_ERROR_INTERNAL if the operating system cannot start the worker.
 */
MtResult mt_job_queue_create(size_t capacity, MtJobQueue **out);

/**
 * @brief Submits a job without waiting for space to free up. Suitable for
 * multiple producers.
 * @param queue Live queue. Submission may race with closing.
 * @param run Function called exactly once on the worker on success.
 * @param context Context that is not copied. Must remain valid until the
 * function returns.
 * @return MT_SUCCESS, MT_ERROR_OUT_OF_MEMORY on a full queue,
 * MT_ERROR_INVALID_ARGUMENT on a closed queue, NULL queue, or NULL function.
 * On error the job is not accepted. On success the job may start before
 * submission returns.
 */
MtResult mt_job_queue_submit(MtJobQueue *queue, MtJobFn run, void *context);

/**
 * @brief Stops new submissions. The worker runs until accepted jobs complete.
 * This call does not wait for jobs to finish. Repeatable.
 * @param queue Live queue. May also be closed from its own worker.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on a NULL queue.
 */
MtResult mt_job_queue_close(MtJobQueue *queue);

/**
 * @brief Closes the queue, waits for all jobs, and frees the queue.
 * @param queue Queue no longer accessed by external producers. The owner
 * calls this alone. NULL is a no-op. The queue cannot be used after success.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT for the worker's own queue,
 * or MT_ERROR_INTERNAL if the worker cannot be joined. On error memory is not
 * freed.
 */
MtResult mt_job_queue_destroy(MtJobQueue *queue);

#endif
