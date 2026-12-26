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

/* Independent byte-graph oracle for small layouts. */
static ir_parallel_stats explicit_segments(size_t size, const ir_move *moves, size_t count,
                                           size_t budget)
{
    const size_t missing = SIZE_MAX;
    size_t successor[256], lengths[256];
    unsigned char predecessor[256] = { 0 }, seen[256] = { 0 }, closed[256];
    CHECK(size <= COUNT(successor));
    ir_parallel_stats stats = { 0 };
    for (size_t i = 0; i < size; ++i)
        successor[i] = missing;
    for (size_t i = 0; i < count; ++i) {
        ir_move move = moves[i];
        if (move.src == move.dst)
            continue;
        stats.moved_bytes += move.length;
        for (size_t j = 0; j < move.length; ++j) {
            successor[move.src + j] = move.dst + j;
            predecessor[move.dst + j] = 1;
        }
    }
    size_t components = 0;
    for (int cycles = 0; cycles <= 1; ++cycles) {
        for (size_t i = 0; i < size; ++i) {
            if (seen[i] || successor[i] == missing || (!cycles && predecessor[i]))
                continue;
            size_t n = 0;
            for (size_t j = i; successor[j] != missing && !seen[j]; j = successor[j]) {
                seen[j] = 1;
                ++n;
            }
            lengths[components] = n;
            closed[components++] = (unsigned char)cycles;
            if (stats.longest_component < n)
                stats.longest_component = n;
        }
    }
    for (size_t limit = 1; limit <= stats.longest_component; ++limit) {
        size_t paid = 0;
        for (size_t i = 0; i < components; ++i) {
            size_t internal = (lengths[i] - 1) / limit;
            paid += internal + (closed[i] && internal);
        }
        if (paid <= budget) {
            stats.max_segment_length = limit;
            stats.scratch_bytes = paid;
            break;
        }
    }
    return stats;
}

static void verify_parallel(size_t size, const ir_move *moves, size_t count, size_t workers)
{
    unsigned char input[256], expected[256], actual[256], scratch[256];
    const size_t budgets[] = { 0, 1, 4, 9, SIZE_MAX };
    CHECK(size <= sizeof(input));
    for (size_t i = 0; i < size; ++i)
        input[i] = (unsigned char)next_random();
    memcpy(expected, input, size);
    CHECK(ir_reference_execute(expected, size, moves, count) == IR_OK);
    ir_plan *plan = NULL;
    CHECK(ir_plan_build_parallel(&plan, size, moves, count) == IR_OK);
    for (size_t i = 0; i < COUNT(budgets); ++i) {
        size_t budget = budgets[i];
        size_t capacity = i % 2 ? SIZE_MAX : budget;
        size_t writes = i % 2 ? budget : SIZE_MAX;
        CHECK(ir_plan_configure_parallel(plan, capacity, writes) == IR_OK);
        ir_parallel_stats expected_stats = explicit_segments(size, moves, count, budget);
        ir_parallel_stats stats = ir_plan_get_parallel_stats(plan);
        CHECK(stats.moved_bytes == expected_stats.moved_bytes);
        CHECK(stats.longest_component == expected_stats.longest_component);
        CHECK(stats.max_segment_length == expected_stats.max_segment_length);
        CHECK(stats.scratch_bytes == expected_stats.scratch_bytes);
        memcpy(actual, input, size);
        if (stats.scratch_bytes) {
            CHECK(ir_plan_execute_parallel(plan, actual, size, scratch,
                                           stats.scratch_bytes - 1, workers) == IR_INVALID);
            CHECK(memcmp(input, actual, size) == 0);
        }
        CHECK(ir_plan_execute_parallel(plan, actual, size, stats.scratch_bytes ? scratch : NULL,
                                       stats.scratch_bytes, workers) == IR_OK);
        CHECK(memcmp(expected, actual, size) == 0);
    }
    ir_plan_destroy(plan);
}

static ir_stage_stats verify_first_return(size_t size, const ir_move *moves, size_t count,
                                          const ir_stage_options *options)
{
    unsigned char initial[256], expected[256], actual[256], scratch[256];
    CHECK(size <= sizeof(initial));
    for (size_t i = 0; i < size; ++i)
        initial[i] = (unsigned char)next_random();
    memcpy(expected, initial, size);
    memcpy(actual, initial, size);
    memset(scratch, 0xa5, sizeof(scratch));
    CHECK(ir_reference_execute(expected, size, moves, count) == IR_OK);

    ir_staged_plan *plan = NULL;
    CHECK(ir_staged_plan_build(&plan, size, moves, count, options) == IR_OK);
    ir_stage_stats stats = ir_staged_plan_get_stats(plan);
    CHECK(!stats.counts_saturated && stats.peak_scratch_bytes <= options->scratch_bytes);
    CHECK(stats.peak_scratch_bytes <= sizeof(scratch));
    CHECK(stats.scratch_writes >= stats.final_snapshot_bytes);
    CHECK(stats.managed_writes >= stats.moved_bytes);
    CHECK(stats.managed_writes - stats.moved_bytes <= stats.scratch_writes - stats.final_snapshot_bytes);
    if (stats.peak_scratch_bytes) {
        CHECK(ir_staged_plan_execute(plan, actual, size, scratch,
                                     stats.peak_scratch_bytes - 1) == IR_INVALID);
        CHECK(memcmp(actual, initial, size) == 0);
    }
    CHECK(ir_staged_plan_execute(plan, actual, size, stats.peak_scratch_bytes ? scratch : NULL,
                                 stats.peak_scratch_bytes) == IR_OK);
    CHECK(memcmp(actual, expected, size) == 0);
    for (size_t i = stats.peak_scratch_bytes; i < sizeof(scratch); ++i)
        CHECK(scratch[i] == 0xa5);
    ir_staged_plan_destroy(plan);
    return stats;
}

static void staged_reverse_waves(void)
{
    const ir_move shift[] = { { 0, 80, 176 } };
    const ir_move mixed[] = { { 0, 32, 32 }, { 32, 0, 32 }, { 64, 144, 112 } };
    const ir_stage_options zero = { .unit_bytes = 4 };
    const ir_stage_options buffered = { .unit_bytes = 4, .scratch_bytes = 4096 };
    ir_stage_stats plain = verify_first_return(256, shift, COUNT(shift), &zero);
    ir_stage_stats staged = verify_first_return(256, shift, COUNT(shift), &buffered);
    CHECK(plain.waves == (IR_REVERSE_WAVES ? 3 : 0));
    CHECK(staged.waves == plain.waves);
    if (IR_REVERSE_WAVES) {
        CHECK(staged.peak_scratch_bytes == 0 && staged.records == 3);
        CHECK(staged.managed_ranges == 3 && staged.managed_writes == 176);
    }
    CHECK(verify_first_return(256, mixed, COUNT(mixed), &buffered).waves == 0);

    ir_staged_plan *plan = NULL;
    CHECK(ir_staged_plan_build_paper(&plan, 256, shift, COUNT(shift), &buffered) == IR_OK);
    ir_stage_stats paper = ir_staged_plan_get_stats(plan);
    CHECK(paper.waves == 0 && paper.final_snapshot_bytes == 256);
    ir_staged_plan_destroy(plan);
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
        size_t size = 1 + (src_end > dst_end ? src_end : dst_end);
        verify(size, moves, count);
        if (trial % 29 == 0)
            verify_parallel(size, moves, count, 1);
        if (trial % 7 == 0) {
            const size_t limits[] = { 128, 48, 16 };
            const ir_stage_options options = { 1, trial % 12, limits, COUNT(limits) };
            verify_first_return(size, moves, count, &options);
        }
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

static void fibonacci_budget(void)
{
    const ir_move moves[] = { { 0, 14930352, 9227465 }, { 9227465, 0, 14930352 } };
    const size_t budgets[] = { 0, 1, 256, 1024, 4096 };
    const size_t staged[] = { 0, 0, 256, 1024, 4096 };
    const size_t limits[] = { 24157817, 24157817, 94367, 23592, 5898 };
    ir_plan *plan = NULL;
    CHECK(ir_plan_build_parallel(&plan, 24157817, moves, COUNT(moves)) == IR_OK);
    for (size_t i = 0; i < COUNT(budgets); ++i) {
        CHECK(ir_plan_configure_parallel(plan, budgets[i], SIZE_MAX) == IR_OK);
        ir_parallel_stats stats = ir_plan_get_parallel_stats(plan);
        CHECK(stats.longest_component == 24157817);
        CHECK(stats.max_segment_length == limits[i]);
        CHECK(stats.scratch_bytes == staged[i]);
    }
    CHECK(ir_plan_configure_parallel(plan, 4096, 2415) == IR_OK);
    ir_parallel_stats limited = ir_plan_get_parallel_stats(plan);
    CHECK(limited.scratch_bytes <= 2415 && limited.max_segment_length == 10004);
    CHECK(ir_plan_configure_parallel(plan, 4096, 0) == IR_OK);
    ir_parallel_stats zero = ir_plan_get_parallel_stats(plan);
    CHECK(zero.scratch_bytes == 0 && zero.max_segment_length == 24157817);
    ir_plan_destroy(plan);
}

static size_t gcd(size_t a, size_t b)
{
    while (b) {
        size_t remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}

static void bulk_rotations(void)
{
    enum { BASE = 3, MAX_PERIOD = 65 };
    unsigned char input[BASE + MAX_PERIOD + 4], expected[sizeof(input)], actual[sizeof(input)];
    unsigned char scratch[MAX_PERIOD + 8];
    for (size_t period = 3; period <= MAX_PERIOD; ++period) {
        for (size_t left = 1; left < period; ++left) {
            size_t right = period - left;
            /* Split one block so recognition must work across three leaves. */
            ir_move moves[3];
            if (left > 1) {
                moves[0] = (ir_move){ BASE + left, BASE, right };
                moves[1] = (ir_move){ BASE, BASE + right, 1 };
                moves[2] = (ir_move){ BASE + 1, BASE + right + 1, left - 1 };
            } else {
                moves[0] = (ir_move){ BASE + 2, BASE + 1, right - 1 };
                moves[1] = (ir_move){ BASE, BASE + right, left };
                moves[2] = (ir_move){ BASE + 1, BASE, 1 };
            }
            for (size_t j = 0; j < sizeof(input); ++j)
                input[j] = (unsigned char)next_random();
            memcpy(expected, input, sizeof(expected));
            CHECK(ir_reference_execute(expected, sizeof(expected), moves, COUNT(moves)) == IR_OK);

            ir_plan *plan = NULL;
            CHECK(ir_plan_build(&plan, sizeof(actual), moves, COUNT(moves)) == IR_OK);
            size_t cycle_width = gcd(left, right);
            const size_t budgets[] = { 0, cycle_width - 1, cycle_width, cycle_width + 1,
                                       period / 2 + 1, period, sizeof(scratch) };
            for (size_t i = 0; i < COUNT(budgets); ++i) {
                size_t bound = budgets[i];
                size_t capacity = i % 2 ? sizeof(scratch) : bound;
                size_t write_limit = i % 2 ? bound : SIZE_MAX;
                size_t used = ir_plan_bulk_scratch_bytes(plan, capacity, write_limit);
                size_t expected_used = bound < cycle_width ? 0 : (bound < period ? bound : period);
                CHECK(used == expected_used);
                memcpy(actual, input, sizeof(actual));
                memset(scratch, 0xa5, sizeof(scratch));
                CHECK(ir_plan_execute_bulk(plan, actual, sizeof(actual), used ? scratch : NULL,
                                          used, write_limit) == IR_OK);
                CHECK(memcmp(actual, expected, sizeof(actual)) == 0);
                CHECK(memcmp(scratch, input + BASE, used) == 0);
                for (size_t j = used; j < sizeof(scratch); ++j)
                    CHECK(scratch[j] == 0xa5);
            }
            ir_plan_destroy(plan);
        }
    }
}

static void bulk_fallback(void)
{
    const ir_move moves[] = { { 0, 4, 4 }, { 4, 0, 4 }, { 12, 13, 8 } };
    unsigned char expect[23], actual[23], scratch[23];
    for (size_t i = 0; i < sizeof(actual); ++i)
        actual[i] = (unsigned char)i;
    memcpy(expect, actual, sizeof(actual));
    memset(scratch, 0xa5, sizeof(scratch));
    CHECK(ir_reference_execute(expect, sizeof(expect), moves, COUNT(moves)) == IR_OK);
    ir_plan *plan = NULL;
    CHECK(ir_plan_build(&plan, sizeof(actual), moves, COUNT(moves)) == IR_OK);
    CHECK(ir_plan_bulk_scratch_bytes(plan, sizeof(scratch), SIZE_MAX) == 0);
    CHECK(ir_plan_execute_bulk(plan, actual, sizeof(actual), scratch, sizeof(scratch), SIZE_MAX) == IR_OK);
    CHECK(memcmp(actual, expect, sizeof(actual)) == 0);
    for (size_t i = 0; i < sizeof(scratch); ++i)
        CHECK(scratch[i] == 0xa5);
    ir_plan_destroy(plan);
}

static void first_return_examples(void)
{
    /* Two blocks on a four-byte axis, with a physical gap between them. */
    const ir_move closed[] = { { 8, 56, 20 }, { 56, 8, 20 } };
    const ir_move partial[] = { { 8, 16, 44 }, { 72, 64, 12 } };
    const ir_move rotation[] = { { 4, 24, 28 }, { 32, 4, 20 } };
    const size_t thresholds[] = { 44, 24, 12 };
    const ir_stage_options options = { 4, 7, thresholds, COUNT(thresholds) };
    verify_first_return(80, closed, COUNT(closed), &options);
    ir_stage_stats open = verify_first_return(90, partial, COUNT(partial), &options);
    CHECK(open.stages == 1 && open.scratch_writes == open.final_snapshot_bytes);
    ir_stage_stats reuse = verify_first_return(56, rotation, COUNT(rotation), &options);
    CHECK(reuse.stages > 1 && reuse.peak_scratch_bytes == 4);
    CHECK(reuse.scratch_writes > reuse.final_snapshot_bytes);

    const ir_move fibonacci[] = { { 0, 14930352, 9227465 }, { 9227465, 0, 14930352 } };
    ir_staged_plan *plan = NULL;
    const ir_stage_options snapshot = { 1, 4096, NULL, 0 };
    CHECK(ir_staged_plan_build(&plan, 24157817, fibonacci, COUNT(fibonacci), &snapshot) == IR_OK);
    ir_stage_stats stats = ir_staged_plan_get_stats(plan);
    CHECK(stats.final_snapshot_bytes == 2584 && stats.peak_scratch_bytes == 2584);
    CHECK(stats.records == 42 && stats.managed_ranges == 17711 && stats.managed_writes == 24157817);
    ir_staged_plan_destroy(plan);

    const size_t invalid_limits[] = { 12, 24 };
    const ir_stage_options invalid = { 4, 8, invalid_limits, COUNT(invalid_limits) };
    CHECK(ir_staged_plan_build(&plan, 56, rotation, COUNT(rotation), &invalid) == IR_INVALID && !plan);
    CHECK(ir_staged_plan_build(&plan, 24157817, fibonacci, COUNT(fibonacci), &options) == IR_INVALID && !plan);
    verify_first_return(0, NULL, 0, &snapshot);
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
    staged_reverse_waves();
    validation();
    plan_without_payload();
    long_nine_byte_shifts();
    const ir_move parallel_paths[] = { { 0, 1, 27 }, { 40, 46, 44 }, { 140, 150, 10 }, { 150, 140, 10 } };
    const ir_move parallel_cycle[] = { { 0, 89, 55 }, { 55, 0, 89 } };
    const ir_move parallel_shift[] = { { 1, 4, 97 } };
    verify_parallel(165, parallel_paths, COUNT(parallel_paths), 4);
    verify_parallel(146, parallel_cycle, COUNT(parallel_cycle), 4);
    verify_parallel(102, parallel_shift, COUNT(parallel_shift), 4);
    verify_parallel(0, NULL, 0, 4);
    fibonacci_budget();
    bulk_rotations();
    bulk_fallback();
    first_return_examples();
    puts("All relocation tests passed.");
}
