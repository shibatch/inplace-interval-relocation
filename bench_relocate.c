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

static void measure_bulk(const char *name, const ir_move *moves, size_t count, size_t budget)
{
    size_t size = layout_size(moves, count);
    ir_plan *plan = NULL;
    double start = wall_seconds();
    require_success(ir_plan_build(&plan, size, moves, count));
    double planning_us = (wall_seconds() - start) * 1e6;
    ir_plan_stats stats = ir_plan_get_stats(plan);
    unsigned char *buffer = malloc(size ? size : 1);
    if (!buffer)
        require_success(IR_NOMEM);
    memset(buffer, 0x5a, size);

    const size_t budgets[] = { 0, budget };
    size_t cases = budget ? COUNT(budgets) : 1;
    for (size_t i = 0; i < cases; ++i) {
        size_t used = ir_plan_bulk_scratch_bytes(plan, budgets[i], SIZE_MAX);
        unsigned char *scratch = NULL;
        if (used) {
            scratch = malloc(used);
            if (!scratch)
                require_success(IR_NOMEM);
            memset(scratch, 0x5a, used);
        }
        start = wall_seconds();
        for (int run = 0; run < PARALLEL_RUNS; ++run)
            require_success(ir_plan_execute_bulk(plan, buffer, size, scratch, used, SIZE_MAX));
        double elapsed_ms = (wall_seconds() - start) * 1e3 / PARALLEL_RUNS;
        free(scratch);
        printf("%-24s %12zu %12zu %12zu %12.3f %13.6f\n", name, budgets[i], used,
               stats.records, planning_us, elapsed_ms);
    }
    free(buffer);
    ir_plan_destroy(plan);
}

typedef struct {
    ir_stage_options options;
    size_t runs;
    int paper_policy;
} first_return_bench;

static void print_first_return_header(size_t runs)
{
    fputs("Layout\tUnit (B)\tInput moves\tMoved bytes\tStages\tPlan records\tActive paths\tCycle groups\t"
          "Scratch capacity\tPeak scratch\tFinal snapshot\tScratch saves\tScratch writes\tManaged writes\tManaged ranges\t"
          "Mean width (B)\tAmplification\tPlan (us)\tReverse waves", stdout);
    puts(runs ? "\tExecute (ms)\tFull snapshot (ms)\tFull snapshot copy bytes" : "");
}

static void measure_first_return(const char *name, const ir_move *moves, size_t count,
                                 const first_return_bench *bench)
{
    size_t size = layout_size(moves, count);
    ir_staged_plan *plan = NULL;
    double start = wall_seconds();
    if (bench->paper_policy)
        require_success(ir_staged_plan_build_paper(&plan, size, moves, count, &bench->options));
    else
        require_success(ir_staged_plan_build(&plan, size, moves, count, &bench->options));
    double planning_us = (wall_seconds() - start) * 1e6;
    ir_stage_stats stats = ir_staged_plan_get_stats(plan);
    if (stats.counts_saturated)
        fail("First-return benchmark counts exceed uintmax_t.\n");
    long double width = stats.managed_ranges ? (long double)stats.managed_writes / stats.managed_ranges : 0;
    long double amp = stats.moved_bytes ?
        ((long double)stats.managed_writes + stats.scratch_writes) / stats.moved_bytes : 0;
    printf("%s\t%zu\t%zu\t%zu\t%zu\t%" PRIuMAX "\t%zu\t%zu\t%zu\t%zu\t%zu\t%" PRIuMAX
           "\t%" PRIuMAX "\t%" PRIuMAX "\t%" PRIuMAX "\t%.2Lf\t",
           name, bench->options.unit_bytes, count, stats.moved_bytes, stats.stages, stats.records,
           stats.active_paths, stats.cycle_groups, bench->options.scratch_bytes, stats.peak_scratch_bytes,
           stats.final_snapshot_bytes,
           stats.scratch_saves, stats.scratch_writes, stats.managed_writes, stats.managed_ranges,
           width);
    if (stats.moved_bytes)
        printf("%.9Lf", amp);
    else
        fputs("n/a", stdout);
    printf("\t%.3f\t%zu", planning_us, stats.waves);
    if (bench->runs) {
        unsigned char *buffer = malloc(size ? size : 1);
        unsigned char *scratch = stats.peak_scratch_bytes ? malloc(stats.peak_scratch_bytes) : NULL;
        if (!buffer || (stats.peak_scratch_bytes && !scratch))
            require_success(IR_NOMEM);
        memset(buffer, 0x5a, size);
        if (scratch)
            memset(scratch, 0x5a, stats.peak_scratch_bytes);
        start = wall_seconds();
        for (size_t i = 0; i < bench->runs; ++i)
            require_success(ir_staged_plan_execute(plan, buffer, size, scratch, stats.peak_scratch_bytes));
        double execution_ms = (wall_seconds() - start) * 1e3 / (double)bench->runs;
        free(scratch);

        size_t snapshot_size = stats.moved_bytes ? size : 0;
        unsigned char *snapshot = snapshot_size ? malloc(snapshot_size) : NULL;
        if (snapshot_size && !snapshot)
            require_success(IR_NOMEM);
        if (snapshot)
            memset(snapshot, 0x5a, snapshot_size);
        start = wall_seconds();
        for (size_t i = 0; i < bench->runs; ++i)
            require_success(ir_reference_execute_with_scratch(buffer, size, moves, count,
                                                               snapshot, snapshot_size));
        double reference_ms = (wall_seconds() - start) * 1e3 / (double)bench->runs;
        printf("\t%.6f\t%.6f\t", execution_ms, reference_ms);
        if (UINTMAX_MAX - snapshot_size < stats.moved_bytes)
            fputs("overflow", stdout);
        else
            printf("%" PRIuMAX, (uintmax_t)snapshot_size + stats.moved_bytes);
        free(snapshot);
        free(buffer);
    }
    putchar('\n');
    fflush(stdout);
    ir_staged_plan_destroy(plan);
}

static void builtin_cases(const first_return_bench *first_return)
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

    const struct {
        const char *name;
        const ir_move *moves;
        size_t count;
    } cases[] = {
        { "Four-byte cycle", four_cycle, COUNT(four_cycle) },
        { "Five/two exchange", five_two, COUNT(five_two) },
        { "Two open paths", open_paths, COUNT(open_paths) },
        { "Mixed open/closed", mixed, COUNT(mixed) },
        { "Single shift", shift, COUNT(shift) },
        { "Two shifts", shifts, COUNT(shifts) },
        { "Reverse waves", waves, COUNT(waves) },
        { "Long open path", long_waves, COUNT(long_waves) },
        { "Equal swap", swap, COUNT(swap) },
        { "Skew swap", skew, COUNT(skew) },
        { "Coprime rotation", rotation, COUNT(rotation) }
    };
    if (first_return)
        print_first_return_header(first_return->runs);
    else
        print_header(0);
    for (size_t i = 0; i < COUNT(cases); ++i) {
        if (first_return) {
            if (!first_return->options.threshold_count) {
                first_return_bench zero = *first_return;
                zero.options.scratch_bytes = 0;
                measure_first_return(cases[i].name, cases[i].moves, cases[i].count, &zero);
            }
            measure_first_return(cases[i].name, cases[i].moves, cases[i].count, first_return);
        } else {
            measure(cases[i].name, cases[i].moves, cases[i].count, 0);
        }
    }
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

static size_t *read_thresholds(size_t count, char *const *arguments)
{
    size_t *thresholds = count ? malloc(count * sizeof(*thresholds)) : NULL;
    if (count && !thresholds)
        require_success(IR_NOMEM);
    for (size_t i = 0; i < count; ++i) {
        const char *argument = arguments[i];
        thresholds[i] = read_number(&argument, "");
    }
    return thresholds;
}

/* Each layout is a name line, a record count (and unit for first-return),
 * then src dst length rows. */
static void input_cases(int plan_only, size_t workers, size_t budget, int bulk,
                        first_return_bench *first_return)
{
    char name[128], line[128];
    if (first_return)
        print_first_return_header(first_return->runs);
    else if (workers)
        printf("%-24s %8s %12s %12s %13s %12s %13s\n", "Layout", "Workers", "Budget bytes",
               "Scratch bytes", "Max. segment", "Select (us)", "Execute (ms)");
    else if (bulk)
        printf("%-24s %12s %12s %12s %12s %13s\n", "Layout", "Budget bytes", "Scratch bytes",
               "Plan records", "Plan (us)", "Execute (ms)");
    else
        print_header(plan_only);
    while (fgets(name, sizeof(name), stdin)) {
        name[strcspn(name, "\r\n")] = '\0';
        if (!name[0] || !fgets(line, sizeof(line), stdin))
            fail("Expected a layout name and move count.\n");
        const char *cursor = line;
        size_t count = read_number(&cursor, first_return ? " \t" : "\r\n");
        if (first_return)
            first_return->options.unit_bytes = read_number(&cursor, "\r\n");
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
        if (first_return)
            measure_first_return(name, moves, count, first_return);
        else if (workers)
            measure_parallel(name, moves, count, workers, budget);
        else if (bulk)
            measure_bulk(name, moves, count, budget);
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
        builtin_cases(NULL);
    else if (argc >= 2 && strcmp(argv[1], "--first-return-builtin") == 0) {
        size_t count = (size_t)(argc - 2);
        size_t *thresholds = read_thresholds(count, argv + 2);
        const first_return_bench bench = {
            .options = { .unit_bytes = 1, .scratch_bytes = 4096,
                         .thresholds = thresholds, .threshold_count = count },
            .runs = 3
        };
        builtin_cases(&bench);
        free(thresholds);
    } else if (argc == 2 && strcmp(argv[1], "--stdin") == 0)
        input_cases(0, 0, 0, 0, NULL);
    else if (argc == 2 && strcmp(argv[1], "--plan-only") == 0)
        input_cases(1, 0, 0, 0, NULL);
    else if (argc == 4 && strcmp(argv[1], "--parallel") == 0) {
        const char *threads_arg = argv[2], *scratch_arg = argv[3];
        size_t workers = read_number(&threads_arg, "");
        size_t budget = read_number(&scratch_arg, "");
        if (!workers)
            fail("Parallel execution needs at least one worker.\n");
        input_cases(0, workers, budget, 0, NULL);
    } else if (argc == 3 && strcmp(argv[1], "--bulk") == 0) {
        const char *scratch_arg = argv[2];
        input_cases(0, 0, read_number(&scratch_arg, ""), 1, NULL);
    } else if (argc >= 4 && (strcmp(argv[1], "--first-return") == 0 ||
                             strcmp(argv[1], "--paper-policy") == 0)) {
        const char *scratch_arg = argv[2], *runs_arg = argv[3];
        size_t count = (size_t)(argc - 4);
        size_t *thresholds = read_thresholds(count, argv + 4);
        first_return_bench bench = {
            .options = { .scratch_bytes = read_number(&scratch_arg, ""),
                         .thresholds = thresholds, .threshold_count = count },
            .runs = read_number(&runs_arg, ""),
            .paper_policy = strcmp(argv[1], "--paper-policy") == 0
        };
        input_cases(0, 0, 0, 0, &bench);
        free(thresholds);
    } else
        fail("Usage: bench_relocate [--stdin | --plan-only | --first-return-builtin [THRESHOLD_BYTES ...] | --parallel WORKERS SCRATCH_BYTES | "
             "--bulk SCRATCH_BYTES | {--first-return|--paper-policy} SCRATCH_BYTES RUNS [THRESHOLD_BYTES ...]]\n");
}
