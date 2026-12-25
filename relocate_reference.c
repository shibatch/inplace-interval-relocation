#include "relocate.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static bool overlaps(size_t a, size_t a_length, size_t b, size_t b_length)
{
    return a < b + b_length && b < a + a_length;
}

ir_status ir_reference_execute(void *buffer, size_t buffer_size,
                               const ir_move *moves, size_t count)
{
    if (count && !moves)
        return IR_INVALID;
    bool has_work = false;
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
        has_work |= a.src != a.dst;
    }
    if (!has_work)
        return IR_OK;
    if (!buffer)
        return IR_INVALID;

    unsigned char *snapshot = malloc(buffer_size);
    if (!snapshot)
        return IR_NOMEM;
    unsigned char *bytes = buffer;
    memcpy(snapshot, bytes, buffer_size);
    for (size_t i = 0; i < count; ++i) {
        ir_move move = moves[i];
        if (move.src != move.dst)
            memcpy(bytes + move.dst, snapshot + move.src, move.length);
    }
    free(snapshot);
    return IR_OK;
}
