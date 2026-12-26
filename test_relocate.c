#include "relocate.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#ifndef IR_REVERSE_WAVES
#define IR_REVERSE_WAVES 1
#endif

static uint32_t random_state = 0x716ac290u;

static uint32_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static ir_plan_stats verify(size_t size, const ir_move *moves, size_t count)
{
    unsigned char *expected = malloc(size);
    unsigned char *actual = malloc(size);
    unsigned char *scratch = malloc(size);
    CHECK(expected && actual && scratch);

    ir_plan *plan = NULL;
    CHECK(ir_plan_build(&plan, size, moves, count) == IR_OK);
    ir_plan_stats stats = ir_plan_get_stats(plan);
    for (int run = 0; run < 2; ++run) {
        for (size_t i = 0; i < size; ++i)
            expected[i] = (unsigned char)next_random();
        memcpy(actual, expected, size);
        CHECK(ir_reference_execute_with_scratch(expected, size, moves, count, scratch, size) == IR_OK);
        CHECK(ir_plan_execute(plan, actual, size) == IR_OK);
        CHECK(memcmp(actual, expected, size) == 0);
    }
    ir_plan_destroy(plan);
    free(scratch);
    free(actual);
    free(expected);
    return stats;
}

static void shuffle(size_t *order, size_t count)
{
    while (count > 1) {
        size_t other = next_random() % count;
        --count;
        size_t saved = order[count];
        order[count] = order[other];
        order[other] = saved;
    }
}

static void random_layouts(void)
{
    for (size_t trial = 0; trial < 20000; ++trial) {
        ir_move moves[12];
        size_t order[COUNT(moves)];
        size_t count = 1 + next_random() % COUNT(moves);
        size_t gap = trial % 4;
        for (size_t i = 0; i < count; ++i) {
            moves[i].length = 1 + next_random() % 16;
            order[i] = i;
        }
        shuffle(order, count);
        size_t src_end = 0;
        for (size_t i = 0; i < count; ++i) {
            ir_move *move = &moves[order[i]];
            move->src = src_end + next_random() % (gap + 1);
            src_end = move->src + move->length;
        }
        shuffle(order, count);
        size_t dst_end = 0;
        for (size_t i = 0; i < count; ++i) {
            ir_move *move = &moves[order[i]];
            move->dst = dst_end + next_random() % (gap + 1);
            dst_end = move->dst + move->length;
        }
        verify(1 + (src_end > dst_end ? src_end : dst_end), moves, count);
    }
}

static void validation(void)
{
    ir_plan *plan = NULL;
    const ir_move source_overlap[] = { { 0, 0, 2 }, { 1, 4, 2 } };
    const ir_move destination_overlap[] = { { 0, 4, 2 }, { 2, 5, 2 } };
    const ir_move out_of_bounds = { 0, SIZE_MAX, 2 };
    const ir_move zero_length = { 0, 0, 0 };
    CHECK(ir_plan_build(&plan, 8, NULL, 1) == IR_INVALID && !plan);
    CHECK(ir_plan_build(&plan, 8, source_overlap, COUNT(source_overlap)) == IR_INVALID && !plan);
    CHECK(ir_plan_build(&plan, 8, destination_overlap, COUNT(destination_overlap)) == IR_INVALID && !plan);
    CHECK(ir_plan_build(&plan, SIZE_MAX, &out_of_bounds, 1) == IR_INVALID && !plan);
    CHECK(ir_plan_build(&plan, 8, &zero_length, 1) == IR_INVALID && !plan);
    CHECK(ir_plan_build(&plan, 0, NULL, 0) == IR_OK);
    ir_plan_stats empty = ir_plan_get_stats(plan);
    CHECK(empty.records == 0 && empty.waves == 0);
    CHECK(ir_plan_execute(plan, NULL, 0) == IR_OK);
    ir_plan_destroy(plan);

    unsigned char bytes[] = { 1, 2, 3 };
    ir_move move = { 0, 1, 2 };
    CHECK(ir_plan_build(&plan, sizeof(bytes), &move, 1) == IR_OK);
    ir_plan_stats direct = ir_plan_get_stats(plan);
    CHECK(direct.records == 1 && direct.waves == 0);
    move = (ir_move){ 0, 0, 1 };
    CHECK(ir_plan_execute(plan, bytes, sizeof(bytes) - 1) == IR_INVALID);
    CHECK(ir_plan_execute(plan, NULL, sizeof(bytes)) == IR_INVALID);
    CHECK(bytes[0] == 1 && bytes[1] == 2 && bytes[2] == 3);
    CHECK(ir_plan_execute(plan, bytes, sizeof(bytes)) == IR_OK);
    CHECK(bytes[0] == 1 && bytes[1] == 1 && bytes[2] == 2);
    ir_plan_destroy(plan);

    char reference[] = "ABCDEFG";
    const ir_move mixed[] = { { 0, 2, 2 }, { 2, 0, 2 }, { 4, 5, 2 } };
    CHECK(ir_reference_execute(reference, sizeof(reference), source_overlap,
                               COUNT(source_overlap)) == IR_INVALID);
    CHECK(strcmp(reference, "ABCDEFG") == 0);
    CHECK(ir_reference_execute(reference, sizeof(reference), mixed, COUNT(mixed)) == IR_OK);
    CHECK(strcmp(reference, "CDABEEF") == 0);

    char scratch[sizeof(reference)];
    memcpy(reference, "ABCDEFG", sizeof(reference));
    CHECK(ir_reference_execute_with_scratch(reference, sizeof(reference), mixed, COUNT(mixed),
                                            scratch, sizeof(scratch) - 1) == IR_INVALID);
    CHECK(strcmp(reference, "ABCDEFG") == 0);
    CHECK(ir_reference_execute_with_scratch(NULL, 0, NULL, 0, NULL, 0) == IR_OK);
}

static void plan_without_payload(void)
{
    /* Two long open paths and no allocation proportional to their length. */
    size_t length = SIZE_MAX / 4;
    const ir_move moves[] = { { 0, 1, length }, { 2 * length + 1, 2 * length, length } };
    ir_plan *plan = NULL;
    CHECK(ir_plan_build(&plan, 3 * length + 1, moves, COUNT(moves)) == IR_OK);
    ir_plan_destroy(plan);
}

static void long_nine_byte_shifts(void)
{
    const size_t lengths[] = { 9 * 1024, 9 * 65536, 9 * 1048576, (SIZE_MAX / 4) / 9 * 9 };
    for (size_t i = 0; i < COUNT(lengths); ++i) {
        size_t length = lengths[i];
        const ir_move moves[] = { { 0, 9, length }, { 2 * length, 2 * length + 9, length } };
        ir_plan *plan = NULL;
        CHECK(ir_plan_build(&plan, 3 * length + 9, moves, COUNT(moves)) == IR_OK);
        ir_plan_stats stats = ir_plan_get_stats(plan);
        CHECK(stats.waves == 0 && stats.records == 12);
        ir_plan_destroy(plan);
    }
}

static void adjacent_rotations(void)
{
    size_t limit = 4 * sizeof(size_t) + 1;
    for (size_t left = 1; left <= limit; ++left) {
        for (size_t right = 1; right <= limit; ++right) {
            const ir_move moves[] = {
                { 3 + left, 3, right }, { 3, 3 + right, left }, { 1, 1, 2 }
            };
            verify(4 + left + right, moves, COUNT(moves));
        }
    }
}

int main(void)
{
    const ir_move right_shift[] = { { 0, 1, 65536 } };
    const ir_move left_shift[] = { { 1, 0, 65536 } };
    const ir_move both_shifts[] = { { 0, 1, 65536 }, { 70001, 70000, 49000 } };
    const ir_move wide_swap[] = { { 0, 12001, 12001 }, { 12001, 0, 12001 } };
    const ir_move wide_cycle[] = { { 1, 12002, 12001 }, { 12002, 30007, 12001 }, { 30007, 1, 12001 } };
    const ir_move coprime[] = { { 0, 16383, 16384 }, { 16384, 0, 16383 } };
    const ir_move mixed[] = { { 0, 7, 7 }, { 7, 0, 7 }, { 18, 34, 39 }, { 76, 76, 1 } };
    /* The short completed cycle has two virtual edges. The long shift forces
     * the whole layout through the compressed executor. */
    const ir_move virtual_cuts[] = { { 0, 3, 1 }, { 1, 2, 1 }, { 10, 11, 512 } };
    /* These two moves would require 360 reverse waves. */
    const ir_move long_waves[] = { { 0, 64, 11520 }, { 11520, 11584, 11520 } };

    verify(65537, right_shift, COUNT(right_shift));
    verify(65537, left_shift, COUNT(left_shift));
    verify(120000, both_shifts, COUNT(both_shifts));
    verify(24002, wide_swap, COUNT(wide_swap));
    verify(42009, wide_cycle, COUNT(wide_cycle));
    verify(32767, coprime, COUNT(coprime));
    ir_plan_stats mixed_stats = verify(78, mixed, COUNT(mixed));
    CHECK(mixed_stats.waves == (IR_REVERSE_WAVES ? 3 : 0));
    verify(523, virtual_cuts, COUNT(virtual_cuts));
    ir_plan_stats long_stats = verify(23104, long_waves, COUNT(long_waves));
    CHECK(long_stats.waves == 0 && long_stats.records == 10);
    adjacent_rotations();
    random_layouts();
    validation();
    plan_without_payload();
    long_nine_byte_shifts();
    puts("All relocation tests passed.");
}
