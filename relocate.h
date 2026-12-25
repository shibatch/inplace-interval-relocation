#ifndef INTERVAL_RELOCATE_H
#define INTERVAL_RELOCATE_H

#include <stddef.h>

typedef struct {
    size_t src;
    size_t dst;
    size_t length;
} ir_move;

typedef struct ir_plan ir_plan;

typedef struct {
    size_t records;
    size_t waves;
} ir_plan_stats;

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

/* Counts stored copy descriptors, DAG nodes, cycle groups, and direct
 * operations. waves counts nonempty reverse waves. NULL returns zeros. */
ir_plan_stats ir_plan_get_stats(const ir_plan *plan);

void ir_plan_destroy(ir_plan *plan);

/* Optional snapshot-based reference implementation in relocate_reference.c.
 * Takes the same range constraints as ir_plan_build. Keep moves outside buffer. */
ir_status ir_reference_execute(void *buffer, size_t buffer_size,
                               const ir_move *moves, size_t count);

#endif
