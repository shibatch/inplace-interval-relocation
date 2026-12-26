#include "relocate.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static bool overlaps(size_t a, size_t a_length, size_t b, size_t b_length)
{
    return a < b + b_length && b < a + a_length;
}

static ir_status validate_moves(const void *buffer, size_t buffer_size,
                                const ir_move *moves, size_t count, bool *has_work)
{
    *has_work = false;
    if (count && !moves)
        return IR_INVALID;
    for (size_t i = 0; i < count; ++i) {
        ir_move a = moves[i];
        if (!a.length || a.length > buffer_size ||
            a.src > buffer_size - a.length || a.dst > buffer_size - a.length)
            return IR_INVALID;
        for (size_t j = 0; j < i; ++j) {
            ir_move b = moves[j];
            if (overlaps(a.src, a.length, b.src, b.length) ||
                overlaps(a.dst, a.length, b.dst, b.length))
                return IR_INVALID;
        }
        *has_work |= a.src != a.dst;
    }
    if (*has_work && !buffer)
        return IR_INVALID;
    return IR_OK;
}

static void copy_snapshot(unsigned char *bytes, size_t buffer_size,
                          const ir_move *moves, size_t count, unsigned char *snapshot)
{
    memcpy(snapshot, bytes, buffer_size);
    for (size_t i = 0; i < count; ++i) {
        ir_move move = moves[i];
        if (move.src != move.dst)
            memcpy(bytes + move.dst, snapshot + move.src, move.length);
    }
}

ir_status ir_reference_execute_with_scratch(void *buffer, size_t buffer_size,
                                            const ir_move *moves, size_t count,
                                            void *scratch, size_t scratch_size)
{
    bool has_work;
    ir_status status = validate_moves(buffer, buffer_size, moves, count, &has_work);
    if (status != IR_OK || !has_work)
        return status;
    if (!scratch || scratch_size < buffer_size)
        return IR_INVALID;
    copy_snapshot(buffer, buffer_size, moves, count, scratch);
    return IR_OK;
}

ir_status ir_reference_execute(void *buffer, size_t buffer_size,
                               const ir_move *moves, size_t count)
{
    bool has_work;
    ir_status status = validate_moves(buffer, buffer_size, moves, count, &has_work);
    if (status != IR_OK || !has_work)
        return status;
    unsigned char *snapshot = malloc(buffer_size);
    if (!snapshot)
        return IR_NOMEM;
    copy_snapshot(buffer, buffer_size, moves, count, snapshot);
    free(snapshot);
    return IR_OK;
}
