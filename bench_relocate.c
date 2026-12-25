#include "relocate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define MIB ((size_t)1024 * 1024)
#define RUNS 8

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
    if (now == (clock_t)-1) {
        fputs("CPU timing unavailable.\n", stderr);
        exit(EXIT_FAILURE);
    }
    return (double)now / CLOCKS_PER_SEC;
}

static void measure(const char *name, size_t size, const ir_move *moves, size_t count)
{
    unsigned char *buffer = malloc(size);
    if (!buffer)
        require_success(IR_NOMEM);
    memset(buffer, 0x5a, size);

    ir_plan *plan = NULL;
    double start = seconds();
    require_success(ir_plan_build(&plan, size, moves, count));
    double planning_us = (seconds() - start) * 1e6;

    start = seconds();
    for (int i = 0; i < RUNS; ++i)
        require_success(ir_plan_execute(plan, buffer, size));
    double compressed_ms = (seconds() - start) * 1e3 / RUNS;
    ir_plan_destroy(plan);

    start = seconds();
    for (int i = 0; i < RUNS; ++i)
        require_success(ir_reference_execute(buffer, size, moves, count));
    double snapshot_ms = (seconds() - start) * 1e3 / RUNS;
    free(buffer);

    printf("%-20s %11.3f %13.3f %13.3f\n", name, planning_us, compressed_ms, snapshot_ms);
}

int main(void)
{
    const ir_move shift[] = { { 0, 1, 64 * MIB } };
    const ir_move shifts[] = {
        { 0, 1, 32 * MIB }, { 32 * MIB + 2, 32 * MIB + 1, 32 * MIB }
    };
    const ir_move waves[] = {
        { 0, 6 * MIB + 1, 8 * MIB }, { 8 * MIB, 18 * MIB - 1, 8 * MIB },
        { 16 * MIB, 34 * MIB + 2, 8 * MIB }, { 24 * MIB, 26 * MIB + 1, 8 * MIB },
        { 32 * MIB, 46 * MIB + 1, 8 * MIB }, { 40 * MIB, 56 * MIB, 8 * MIB }
    };
    const ir_move swap[] = { { 0, 32 * MIB, 32 * MIB }, { 32 * MIB, 0, 32 * MIB } };
    const ir_move rotation[] = { { 0, 2 * MIB - 1, 2 * MIB }, { 2 * MIB, 0, 2 * MIB - 1 } };

    printf("%-20s %11s %13s %13s\n", "Layout", "Plan (us)", "Execute (ms)", "Snapshot (ms)");
    measure("Single shift", 64 * MIB + 1, shift, COUNT(shift));
    measure("Two shifts", 64 * MIB + 2, shifts, COUNT(shifts));
    measure("Reverse waves", 64 * MIB, waves, COUNT(waves));
    measure("Equal block swap", 64 * MIB, swap, COUNT(swap));
    measure("Coprime rotation", 4 * MIB - 1, rotation, COUNT(rotation));
}
