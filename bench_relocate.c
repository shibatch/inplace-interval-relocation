#define _POSIX_C_SOURCE 200809L
#include "relocate.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define MIB ((size_t)1024 * 1024)
#define RUNS 8
#define PARALLEL_RUNS 3

static void fail(const char *message)
{
    fputs(message, stderr);
    exit(EXIT_FAILURE);
}

static void require_success(ir_status status)
{
    if (status != IR_OK) {
        fprintf(stderr, "Relocation failed (status %d).\n", (int)status);
        exit(EXIT_FAILURE);
    }
}

static double seconds(void)
{
    clock_t now = clock();
    if (now == (clock_t)-1)
        fail("CPU timing unavailable.\n");
    return (double)now / CLOCKS_PER_SEC;
}

static double wall_seconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now))
        fail("Wall-clock timing unavailable.\n");
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

static void print_header(int plan_only)
{
    printf("%-24s %12s %12s %8s %12s %8s %11s", "Layout", "Buffer bytes", "Moved bytes",
           "Moves", "Plan records", "Waves", "Plan (us)");
    if (!plan_only)
        printf(" %13s %18s %19s", "Execute (ms)", "Full snapshot (ms)", "Snapshot copy bytes");
    putchar('\n');
}

static size_t layout_size(const ir_move *moves, size_t count)
{
    size_t size = 0;
    for (size_t i = 0; i < count; ++i) {
        ir_move m = moves[i];
        size_t end = m.src > m.dst ? m.src : m.dst;
        if (m.length > SIZE_MAX - end)
            fail("Move endpoint exceeds size_t.\n");
        end += m.length;
        if (end > size)
            size = end;
    }

    return size;
}

static void measure(const char *name, const ir_move *moves, size_t count, int plan_only)
{
    size_t size = layout_size(moves, count);
    ir_plan *plan = NULL;
    double start = seconds();
    require_success(ir_plan_build(&plan, size, moves, count));
    double planning_us = (seconds() - start) * 1e6;
    ir_plan_stats stats = ir_plan_get_stats(plan);

    size_t moved = 0;
    for (size_t i = 0; i < count; ++i) {
        if (moves[i].src != moves[i].dst)
            moved += moves[i].length;
    }
    printf("%-24s %12zu %12zu %8zu %12zu %8zu %11.3f", name, size, moved, count,
           stats.records, stats.waves, planning_us);

    if (plan_only) {
        ir_plan_destroy(plan);
        putchar('\n');
        return;
    }

    unsigned char *buffer = malloc(size ? size : 1);
    if (!buffer)
        require_success(IR_NOMEM);
    memset(buffer, 0x5a, size);

    start = seconds();
    for (int i = 0; i < RUNS; ++i)
        require_success(ir_plan_execute(plan, buffer, size));
    double proposed_ms = (seconds() - start) * 1e3 / RUNS;
    ir_plan_destroy(plan);

    size_t scratch_size = moved ? size : 0;
    unsigned char *scratch = NULL;
    if (scratch_size) {
        scratch = malloc(scratch_size);
        if (!scratch)
            require_success(IR_NOMEM);
        /* Touch the scratch pages before starting the snapshot timer. */
        memset(scratch, 0x5a, scratch_size);
    }
    start = seconds();
    for (int i = 0; i < RUNS; ++i)
        require_success(ir_reference_execute_with_scratch(buffer, size, moves, count,
                                                          scratch, scratch_size));
    double snapshot_ms = (seconds() - start) * 1e3 / RUNS;
    free(scratch);
    free(buffer);

    printf(" %13.6f %18.6f", proposed_ms, snapshot_ms);
    uintmax_t staged = moved ? size : 0;
    if (UINTMAX_MAX - staged < moved)
        printf(" %19s\n", "overflow");
    else
        printf(" %19" PRIuMAX "\n", staged + moved);
}

static void measure_parallel(const char *name, const ir_move *moves, size_t count,
                             size_t workers, size_t budget)
{
    size_t size = layout_size(moves, count);
    ir_plan *plan = NULL;
    require_success(ir_plan_build_parallel(&plan, size, moves, count));
    unsigned char *buffer = malloc(size ? size : 1);
    if (!buffer)
        require_success(IR_NOMEM);
    memset(buffer, 0x5a, size);

    const size_t budgets[] = { 0, budget };
    size_t cases = budget ? COUNT(budgets) : 1;
    for (size_t i = 0; i < cases; ++i) {
        double start = wall_seconds();
        require_success(ir_plan_configure_parallel(plan, budgets[i], SIZE_MAX));
        double selection_us = (wall_seconds() - start) * 1e6;
        ir_parallel_stats stats = ir_plan_get_parallel_stats(plan);
        unsigned char *scratch = NULL;
        if (stats.scratch_bytes) {
            scratch = malloc(stats.scratch_bytes);
            if (!scratch)
                require_success(IR_NOMEM);
            memset(scratch, 0x5a, stats.scratch_bytes);
        }

        start = wall_seconds();
        for (int run = 0; run < PARALLEL_RUNS; ++run)
            require_success(ir_plan_execute_parallel(plan, buffer, size, scratch,
                                                     stats.scratch_bytes, workers));
        double elapsed_ms = (wall_seconds() - start) * 1e3 / PARALLEL_RUNS;
        free(scratch);
        printf("%-24s %8zu %12zu %12zu %13zu %12.3f %13.6f\n", name, workers,
               budgets[i], stats.scratch_bytes, stats.max_segment_length, selection_us, elapsed_ms);
        fflush(stdout);
    }
    free(buffer);
    ir_plan_destroy(plan);
}

static void builtin_cases(void)
{
    /* Sections 2.1 and 4.4, and Appendix A.4.1 of the paper. */
    const ir_move four_cycle[] = { { 0, 1, 3 }, { 3, 0, 1 } };
    const ir_move five_two[] = { { 0, 2, 5 }, { 5, 0, 2 } };
    const ir_move open_paths[] = { { 0, 1, 3 }, { 8, 9, 2 } };
    const ir_move mixed[] = { { 0, 8, 4 }, { 8, 0, 4 }, { 16, 20, 4 }, { 20, 24, 4 } };
    const ir_move shift[] = { { 0, 1, 64 * MIB } };
    const ir_move shifts[] = {
        { 0, 1, 32 * MIB }, { 32 * MIB + 2, 32 * MIB + 1, 32 * MIB }
    };
    const ir_move waves[] = {
        { 0, 6 * MIB + 1, 8 * MIB }, { 8 * MIB, 18 * MIB - 1, 8 * MIB },
        { 16 * MIB, 34 * MIB + 2, 8 * MIB }, { 24 * MIB, 26 * MIB + 1, 8 * MIB },
        { 32 * MIB, 46 * MIB + 1, 8 * MIB }, { 40 * MIB, 56 * MIB, 8 * MIB }
    };
    const ir_move long_waves[] = { { 0, 65536, 12 * MIB }, { 12 * MIB, 12 * MIB + 65536, 12 * MIB } };
    const ir_move swap[] = { { 0, 16 * MIB, 16 * MIB }, { 16 * MIB, 0, 16 * MIB } };
    const ir_move skew[] = { { 0, 1, 16 * MIB }, { 16 * MIB, 0, 1 } };
    const ir_move rotation[] = { { 0, 2 * MIB - 1, 2 * MIB }, { 2 * MIB, 0, 2 * MIB - 1 } };

    print_header(0);
    measure("Four-byte cycle", four_cycle, COUNT(four_cycle), 0);
    measure("Five/two exchange", five_two, COUNT(five_two), 0);
    measure("Two open paths", open_paths, COUNT(open_paths), 0);
    measure("Mixed open/closed", mixed, COUNT(mixed), 0);
    measure("Single shift", shift, COUNT(shift), 0);
    measure("Two shifts", shifts, COUNT(shifts), 0);
    measure("Reverse waves", waves, COUNT(waves), 0);
    measure("Long open path", long_waves, COUNT(long_waves), 0);
    measure("Equal swap", swap, COUNT(swap), 0);
    measure("Skew swap", skew, COUNT(skew), 0);
    measure("Coprime rotation", rotation, COUNT(rotation), 0);
}

static size_t read_number(const char **cursor, const char *delimiters)
{
    const char *first = *cursor + strspn(*cursor, " \t");
    char *end;
    if (*first < '0' || *first > '9')
        fail("Expected an unsigned decimal number in benchmark input.\n");
    errno = 0;
    uintmax_t value = strtoumax(first, &end, 10);
    if (errno == ERANGE || value > SIZE_MAX || (*end && !strchr(delimiters, *end)))
        fail("Invalid number in benchmark input.\n");
    *cursor = end;
    return (size_t)value;
}

/* Each layout is a name line, a record count, then src dst length rows. */
static void input_cases(int plan_only, size_t workers, size_t budget)
{
    char name[128], line[128];
    if (workers)
        printf("%-24s %8s %12s %12s %13s %12s %13s\n", "Layout", "Workers", "Budget bytes",
               "Scratch bytes", "Max. segment", "Select (us)", "Execute (ms)");
    else
        print_header(plan_only);
    while (fgets(name, sizeof(name), stdin)) {
        name[strcspn(name, "\r\n")] = '\0';
        if (!name[0] || !fgets(line, sizeof(line), stdin))
            fail("Expected a layout name and move count.\n");
        const char *cursor = line;
        size_t count = read_number(&cursor, "\r\n");
        if (count > SIZE_MAX / sizeof(ir_move))
            fail("Move list is too large.\n");
        ir_move *moves = count ? malloc(count * sizeof(*moves)) : NULL;
        if (count && !moves)
            require_success(IR_NOMEM);
        for (size_t i = 0; i < count; ++i) {
            if (!fgets(line, sizeof(line), stdin))
                fail("Missing move record.\n");
            cursor = line;
            moves[i].src = read_number(&cursor, " \t");
            moves[i].dst = read_number(&cursor, " \t");
            moves[i].length = read_number(&cursor, "\r\n");
        }
        if (workers)
            measure_parallel(name, moves, count, workers, budget);
        else
            measure(name, moves, count, plan_only);
        free(moves);
    }
    if (ferror(stdin))
        fail("Could not read benchmark input.\n");
}

int main(int argc, char **argv)
{
    if (argc == 1)
        builtin_cases();
    else if (argc == 2 && strcmp(argv[1], "--stdin") == 0)
        input_cases(0, 0, 0);
    else if (argc == 2 && strcmp(argv[1], "--plan-only") == 0)
        input_cases(1, 0, 0);
    else if (argc == 4 && strcmp(argv[1], "--parallel") == 0) {
        const char *threads_arg = argv[2], *scratch_arg = argv[3];
        size_t workers = read_number(&threads_arg, "");
        size_t budget = read_number(&scratch_arg, "");
        if (!workers)
            fail("Parallel execution needs at least one worker.\n");
        input_cases(0, workers, budget);
    } else
        fail("Usage: bench_relocate [--stdin | --plan-only | --parallel WORKERS SCRATCH_BYTES]\n");
}
