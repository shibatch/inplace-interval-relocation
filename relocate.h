#ifndef INTERVAL_RELOCATE_H
#define INTERVAL_RELOCATE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t src;
    size_t dst;
    size_t length;
} ir_move;

typedef struct ir_plan ir_plan;
typedef struct ir_staged_plan ir_staged_plan;

typedef struct {
    size_t unit_bytes;
    size_t scratch_bytes;
    const size_t *thresholds;
    size_t threshold_count;
} ir_stage_options;

typedef struct {
    size_t moved_bytes, peak_scratch_bytes, final_snapshot_bytes;
    size_t active_paths, cycle_groups, stages, waves;
    uintmax_t records, scratch_saves, scratch_writes, managed_writes, managed_ranges;
    int counts_saturated;
} ir_stage_stats;

typedef struct {
    size_t records;
    size_t waves;
} ir_plan_stats;

typedef struct {
    size_t moved_bytes;
    size_t longest_component;
    size_t max_segment_length;
    size_t scratch_bytes;
} ir_parallel_stats;

typedef enum {
    IR_OK = 0,
    IR_INVALID,
    IR_NOMEM
} ir_status;

/* All offsets and lengths are in bytes. Source ranges must be pairwise
 * disjoint, as must destination ranges. Every length must be positive.
 * The plan owns its metadata and may outlive moves. On failure, *out is NULL. */
ir_status ir_plan_build(ir_plan **out, size_t buffer_size,
                        const ir_move *moves, size_t count);

/* Apply the plan to its initial layout. A buffer at least as large as the
 * original buffer size may be used. On error no payload is changed. */
ir_status ir_plan_execute(const ir_plan *plan, void *buffer, size_t buffer_size);

/* Options use byte sizes and thresholds strictly decreasing above usable
 * scratch. Closed layouts use Section 6 first-return reduction. Partial
 * layouts use reverse waves when they cover every move within the planning
 * budget, or the terminal policy otherwise. The plan owns its metadata. */
ir_status ir_staged_plan_build(ir_staged_plan **out, size_t buffer_size,
                               const ir_move *moves, size_t count,
                               const ir_stage_options *options);

/* Reproduce the Section 6 policy and its symbolic counts on partial layouts. */
ir_status ir_staged_plan_build_paper(ir_staged_plan **out, size_t buffer_size,
                                     const ir_move *moves, size_t count,
                                     const ir_stage_options *options);
ir_stage_stats ir_staged_plan_get_stats(const ir_staged_plan *plan);

/* The caller owns scratch. It must be disjoint from the payload. Pass
 * NULL, 0 for a plan with zero peak scratch. Execution is single-threaded. */
ir_status ir_staged_plan_execute(const ir_staged_plan *plan, void *buffer, size_t buffer_size,
                                 void *scratch, size_t scratch_size);
void ir_staged_plan_destroy(ir_staged_plan *plan);

/* Query the scratch that the single-thread bulk executor can use. Both
 * limits are in bytes. Zero means the plan will execute without staging. */
size_t ir_plan_bulk_scratch_bytes(const ir_plan *plan, size_t scratch_capacity,
                                  size_t extra_write_budget);

/* The buffer and optional scratch occupy disjoint storage. Pass NULL, 0
 * for a zero-scratch run. The same budget applies to total extra writes. */
ir_status ir_plan_execute_bulk(const ir_plan *plan, void *buffer, size_t buffer_size,
                               void *scratch, size_t scratch_size, size_t extra_write_budget);

/* Build the compressed layout for parallel execution. The initial plan uses
 * no external scratch. The same range constraints as ir_plan_build apply. */
ir_status ir_plan_build_parallel(ir_plan **out, size_t buffer_size,
                                 const ir_move *moves, size_t count);

/* Select the shortest feasible segment length using both byte limits. Pass
 * SIZE_MAX for an unrestricted extra-write budget. Reconfigure an idle plan. */
ir_status ir_plan_configure_parallel(ir_plan *plan, size_t scratch_budget,
                                     size_t extra_write_budget);
ir_parallel_stats ir_plan_get_parallel_stats(const ir_plan *plan);

/* The buffer and scratch must be disjoint. NULL scratch is valid when the
 * selected plan needs zero bytes. workers includes the caller and is positive. */
ir_status ir_plan_execute_parallel(const ir_plan *plan, void *buffer, size_t buffer_size,
                                   void *scratch, size_t scratch_size, size_t workers);

/* Counts stored copy descriptors, DAG nodes, cycle groups, and direct
 * operations. waves counts nonempty reverse waves. NULL returns zeros. */
ir_plan_stats ir_plan_get_stats(const ir_plan *plan);

void ir_plan_destroy(ir_plan *plan);

/* Optional snapshot-based reference implementation in relocate_reference.c.
 * Takes the same range constraints as ir_plan_build. Keep moves outside buffer. */
ir_status ir_reference_execute(void *buffer, size_t buffer_size,
                               const ir_move *moves, size_t count);

/* Use caller-owned scratch of at least buffer_size bytes when moves do work.
 * The scratch, buffer, and move array must occupy disjoint storage. */
ir_status ir_reference_execute_with_scratch(void *buffer, size_t buffer_size,
                                            const ir_move *moves, size_t count,
                                            void *scratch, size_t scratch_size);

#endif
