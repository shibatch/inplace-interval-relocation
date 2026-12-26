#include "relocate.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if !defined(IR_NO_THREADS) && !defined(__STDC_NO_THREADS__)
#define IR_THREADS 1
#include <threads.h>
#endif

#define NONE SIZE_MAX
#ifndef IR_REVERSE_WAVES
#define IR_REVERSE_WAVES 1
#endif
#ifndef IR_ROTATION_FAST_PATH
#define IR_ROTATION_FAST_PATH 1
#endif

enum row { SOURCE, DESTINATION };

typedef struct {
    size_t start, end, label;
} range;

typedef struct {
    size_t prev, next;
} link;

typedef struct {
    ir_move move;
    bool virtual_edge;
    size_t width, path;
    link links[2];
} label;

enum node_kind { LEAF, CONCAT, REPEAT };

typedef struct {
    size_t first_src, low, high, lanes;
    size_t forward, backward;
} copy_shape;

typedef struct {
    enum node_kind kind;
    size_t edges, depth;
    size_t real_prefix, real_suffix, longest_real;
    size_t virtual_edges;
    size_t bulk_width;
    copy_shape copy;
    size_t first_src, first_dst, last_src, last_dst;
    bool first_virtual;
    union {
        ir_move leaf;
        struct { size_t first, second; } concat;
        struct { size_t child, start, stride; bool descending; } repeat;
    } as;
} node;

typedef struct {
    size_t width, path;
} group;

typedef struct {
    size_t base, left, right;
} rotation;

typedef struct {
    size_t base, period, forward, cycle_width;
} modular_layout;

struct ir_plan {
    size_t buffer_size;
    bool parallel;
    bool first_return, partial, terminal;
    ir_parallel_stats parallel_stats;
    ir_move direct;
    rotation rotate;
    modular_layout bulk;
    ir_move *wave_copies;
    size_t wave_copy_count, wave_count;
    node *nodes;
    size_t node_count, node_capacity, depth;
    group *groups;
    size_t group_count;
    group *active;
    size_t active_count;
};

struct ir_staged_plan {
    ir_plan **stages;
    size_t buffer_size, capacity, depth;
    ir_stage_stats stats;
};

static void *array_alloc(size_t count, size_t item_size)
{
    if (count > (size_t)PTRDIFF_MAX / item_size)
        return NULL;
    return malloc(count * item_size);
}

static size_t min_size(size_t a, size_t b)
{
    return a < b ? a : b;
}

static size_t max_size(size_t a, size_t b)
{
    return a > b ? a : b;
}

static size_t ceil_div(size_t n, size_t d)
{
    return n / d + (n % d != 0);
}

static size_t repeat_offset(const node *n, size_t repetition)
{
    size_t distance = repetition * n->as.repeat.stride;
    return n->as.repeat.descending ? n->as.repeat.start - distance
                                  : n->as.repeat.start + distance;
}

static bool matching_step(size_t a, size_t b)
{
    return !a || !b || a == b;
}

/* Offsets translate every vertex in a node equally. lanes is the number of
 * consecutive offsets starting at zero that fit all original leaf ranges.
 * A zero lane count leaves execution to the normal DAG traversal. */
static copy_shape summarize_copies(const ir_plan *plan, const node *n)
{
    if (n->virtual_edges)
        return (copy_shape){ 0 };
    if (n->kind == LEAF) {
        ir_move move = n->as.leaf;
        size_t low = min_size(move.src, move.dst), high = max_size(move.src, move.dst);
        size_t step = high - low;
        return (copy_shape){ move.src, low, high, move.length,
                             move.dst > move.src ? step : 0, move.dst < move.src ? step : 0 };
    }
    if (n->kind == CONCAT) {
        copy_shape a = plan->nodes[n->as.concat.first].copy;
        copy_shape b = plan->nodes[n->as.concat.second].copy;
        if (!a.lanes || !b.lanes || !matching_step(a.forward, b.forward) ||
            !matching_step(a.backward, b.backward))
            return (copy_shape){ 0 };
        return (copy_shape){ a.first_src, min_size(a.low, b.low), max_size(a.high, b.high),
                             min_size(a.lanes, b.lanes), max_size(a.forward, b.forward),
                             max_size(a.backward, b.backward) };
    }
    const node *child = &plan->nodes[n->as.repeat.child];
    copy_shape shape = child->copy;
    size_t first = n->as.repeat.start, last = repeat_offset(n, n->edges / child->edges - 1);
    size_t high = max_size(first, last);
    if (high >= shape.lanes)
        return (copy_shape){ 0 };
    shape.first_src += first;
    shape.low += min_size(first, last);
    shape.high += high;
    shape.lanes -= high;
    return shape;
}

static void sift_range(range *ranges, size_t count, size_t root)
{
    range value = ranges[root];
    while (root < count / 2) {
        size_t child = 2 * root + 1;
        if (child + 1 < count && ranges[child].start < ranges[child + 1].start)
            ++child;
        if (value.start >= ranges[child].start)
            break;
        ranges[root] = ranges[child];
        root = child;
    }
    ranges[root] = value;
}

/* Heapsort gives a worst-case bound independent of the C library's qsort. */
static void sort_ranges(range *ranges, size_t count)
{
    for (size_t i = count / 2; i; --i)
        sift_range(ranges, count, i - 1);
    while (count > 1) {
        --count;
        range last = ranges[count];
        ranges[count] = ranges[0];
        ranges[0] = last;
        sift_range(ranges, count, 0);
    }
}

static bool disjoint(const range *ranges, size_t count)
{
    for (size_t i = 1; i < count; ++i) {
        if (ranges[i - 1].end > ranges[i].start)
            return false;
    }
    return true;
}

/* Subtract sorted disjoint ranges, retaining the boundaries of a. */
static size_t difference(const range *a, const range *b, size_t count, range *out)
{
    size_t j = 0, used = 0;
    for (size_t i = 0; i < count; ++i) {
        size_t start = a[i].start, end = a[i].end;
        while (j < count && b[j].end <= start)
            ++j;
        while (j < count && b[j].start < end) {
            if (start < b[j].start)
                out[used++] = (range){ start, b[j].start, 0 };
            start = b[j].end;
            if (start >= end)
                break;
            ++j;
        }
        if (start < end)
            out[used++] = (range){ start, end, 0 };
    }
    return used;
}

static size_t normalize(range *ranges, size_t count)
{
    sort_ranges(ranges, count);
    size_t used = 0;
    for (size_t i = 0; i < count; ++i) {
        if (used && ranges[used - 1].end == ranges[i].start)
            ranges[used - 1].end = ranges[i].end;
        else
            ranges[used++] = ranges[i];
    }
    return used;
}

static void *grow_array(void *items, size_t item_size, size_t *capacity)
{
    size_t limit = (size_t)PTRDIFF_MAX / item_size;
    if (*capacity == limit)
        return NULL;
    size_t grown = *capacity ? *capacity + min_size(*capacity, limit - *capacity)
                             : min_size(16, limit);
    void *result = realloc(items, grown * item_size);
    if (result)
        *capacity = grown;
    return result;
}

static size_t longest_open_path(const ir_plan *plan)
{
    size_t longest = 0;
    for (size_t i = 0; i < plan->group_count; ++i) {
        const node *root = &plan->nodes[plan->groups[i].path];
        if (root->virtual_edges) {
            longest = max_size(longest, root->longest_real);
            longest = max_size(longest, root->real_prefix + root->real_suffix);
        }
    }
    return longest;
}

/* Appendix A costs O(R log(1 + R)) time and O(R) descriptors per wave.
 * Bound both by a constant multiple of the compressed planning budgets. */
static size_t reverse_wave_limit(size_t count, size_t compressed_records)
{
    const size_t planning_factor = 32;
    size_t log_count = 0;
    for (size_t n = count; n; n /= 2)
        ++log_count;
    if (count > SIZE_MAX / log_count)
        return 0;
    size_t per_wave = count * log_count;
    size_t work = per_wave + min_size(compressed_records, SIZE_MAX - per_wave);
    return (planning_factor * min_size(work, SIZE_MAX / planning_factor)) / per_wave;
}

/* Lower Appendix A's waves after the compressed plan is available. */
static void plan_reverse_waves(ir_plan *plan, const ir_move *moves,
                               const range *destinations, size_t count,
                               const range *terminals, size_t terminal_count)
{
    if (!IR_REVERSE_WAVES || !terminal_count)
        return;
    size_t terminal_bytes = 0;
    for (size_t i = 0; i < terminal_count; ++i)
        terminal_bytes += terminals[i].end - terminals[i].start;
    /* The terminal volume bounds every wave. A word-sized wave cannot
     * create a bulk copy, so keep those paths in the compressed plan. */
    if (terminal_bytes <= sizeof(size_t))
        return;
    size_t limit = reverse_wave_limit(count, plan->node_count + plan->group_count + plan->active_count);
    size_t longest = 0;
    if (!plan->active_count) {
        longest = longest_open_path(plan);
        if (!longest || longest > limit)
            return;
        limit = longest;
    }
    /* The disjoint frontiers can collectively be split at most once per
     * destination endpoint. Each frontier fits in this bound. */
    size_t capacity = terminal_count + 2 * count;
    range *storage = array_alloc(2 * capacity, sizeof(*storage));
    if (!storage)
        return;
    range *frontier = storage, *next = storage + capacity;
    memcpy(frontier, terminals, terminal_count * sizeof(*frontier));
    size_t frontier_count = normalize(frontier, terminal_count);

    ir_move *copies = NULL;
    size_t used = 0, copy_capacity = 0, covered = 0, waves = 0;
    for (;;) {
        size_t next_count = 0, first_copy = used;
        for (size_t i = 0, j = 0; i < frontier_count && j < count;) {
            range f = frontier[i], d = destinations[j];
            size_t start = f.start > d.start ? f.start : d.start;
            size_t end = min_size(f.end, d.end);
            if (start < end) {
                if (waves == limit)
                    goto done;
                size_t src = moves[d.label].src + (start - d.start);
                size_t length = end - start;
                next[next_count++] = (range){ src, src + length, 0 };
                covered += length;
                ir_move *last = used > first_copy ? &copies[used - 1] : NULL;
                if (last && last->src + last->length == src && last->dst + last->length == start) {
                    last->length += length;
                } else {
                    if (used == copy_capacity) {
                        ir_move *grown = grow_array(copies, sizeof(*copies), &copy_capacity);
                        if (!grown)
                            goto done;
                        copies = grown;
                    }
                    copies[used++] = (ir_move){ src, start, length };
                }
            }
            if (f.end <= d.end)
                ++i;
            if (d.end <= f.end)
                ++j;
        }
        if (!next_count)
            break;
        ++waves;
        frontier_count = normalize(next, next_count);
        range *old_frontier = frontier;
        frontier = next;
        next = old_frontier;
    }

    if (longest && waves != longest)
        goto done;
    size_t volume = 0;
    for (size_t i = 0; i < count; ++i)
        volume += destinations[i].end - destinations[i].start;
    if (covered == volume) {
        free(plan->nodes);
        free(plan->groups);
        free(plan->active);
        plan->nodes = NULL;
        plan->groups = NULL;
        plan->active = NULL;
        plan->active_count = 0;
        plan->node_count = plan->node_capacity = plan->depth = plan->group_count = 0;
    } else if (plan->first_return) {
        /* A surviving first-return path can include edges from a wave.
         * Replace the whole stage only when waves cover every move. */
        goto done;
    }
    plan->wave_copies = copies;
    plan->wave_copy_count = used;
    plan->wave_count = waves;
    copies = NULL;

done:
    free(copies);
    free(storage);
}

static label make_label(ir_move move, bool virtual_edge)
{
    return (label){ .move = move, .virtual_edge = virtual_edge, .width = move.length };
}

static bool find_rotation(ir_move a, ir_move b, rotation *out)
{
    if (a.src + a.length != b.src || b.dst != a.src || a.dst != a.src + b.length)
        return false;

    size_t smaller = min_size(a.length, b.length);
    size_t larger = a.length > b.length ? a.length : b.length;
    if (larger == smaller || (smaller > sizeof(size_t) && larger - smaller > sizeof(size_t)))
        return false;

    *out = (rotation){ a.src, a.length, b.length };
    return true;
}

static size_t add_node(ir_plan *plan, node value)
{
    if (plan->node_count == plan->node_capacity) {
        node *nodes = grow_array(plan->nodes, sizeof(*plan->nodes), &plan->node_capacity);
        if (!nodes)
            return NONE;
        plan->nodes = nodes;
    }
    value.copy = summarize_copies(plan, &value);
    if (!value.copy.forward || !value.copy.backward)
        value.bulk_width = max_size(value.copy.forward, value.copy.backward);
    if (value.kind == LEAF) {
        value.first_src = value.last_src = value.as.leaf.src;
        value.first_dst = value.last_dst = value.as.leaf.dst;
        value.first_virtual = value.virtual_edges != 0;
    } else if (value.kind == CONCAT) {
        const node *first = &plan->nodes[value.as.concat.first];
        const node *last = &plan->nodes[value.as.concat.second];
        value.first_src = first->first_src;
        value.first_dst = first->first_dst;
        value.last_src = last->last_src;
        value.last_dst = last->last_dst;
        value.first_virtual = first->first_virtual;
    } else {
        const node *child = &plan->nodes[value.as.repeat.child];
        size_t first = value.as.repeat.start;
        size_t last = repeat_offset(&value, value.edges / child->edges - 1);
        value.first_src = child->first_src + first;
        value.first_dst = child->first_dst + first;
        value.last_src = child->last_src + last;
        value.last_dst = child->last_dst + last;
        value.first_virtual = child->first_virtual;
    }
    /* Section 6.3's run summary. Slice offsets preserve real/virtual flags. */
    if (!value.virtual_edges) {
        value.real_prefix = value.real_suffix = value.longest_real = value.edges;
    } else if (value.kind == CONCAT) {
        const node *first = &plan->nodes[value.as.concat.first];
        const node *second = &plan->nodes[value.as.concat.second];
        value.real_prefix = first->real_prefix;
        if (!first->virtual_edges)
            value.real_prefix += second->real_prefix;
        value.real_suffix = second->real_suffix;
        if (!second->virtual_edges)
            value.real_suffix += first->real_suffix;
        value.longest_real = max_size(first->longest_real, second->longest_real);
        value.longest_real = max_size(value.longest_real, first->real_suffix + second->real_prefix);
    } else if (value.kind == REPEAT) {
        const node *child = &plan->nodes[value.as.repeat.child];
        value.real_prefix = child->real_prefix;
        value.real_suffix = child->real_suffix;
        value.longest_real = child->longest_real;
        if (value.edges > child->edges)
            value.longest_real = max_size(value.longest_real, child->real_suffix + child->real_prefix);
    }
    if (value.depth > plan->depth)
        plan->depth = value.depth;
    size_t id = plan->node_count++;
    plan->nodes[id] = value;
    return id;
}

static size_t concat(ir_plan *plan, size_t first, size_t second)
{
    const node *a = &plan->nodes[first], *b = &plan->nodes[second];
    size_t depth = a->depth > b->depth ? a->depth : b->depth;
    return add_node(plan, (node){
        .kind = CONCAT, .edges = a->edges + b->edges, .depth = depth + 1,
        .virtual_edges = a->virtual_edges + b->virtual_edges, .as.concat = { first, second }
    });
}

/* A source-row winner appends its slices in descending offset order.
 * A destination-row winner prepends them in ascending offset order. */
static bool extend_path(ir_plan *plan, label *loser, const label *winner,
                        enum row row, size_t start, size_t stride, size_t passes)
{
    size_t child = winner->path;
    size_t part = child;
    if (start || passes > 1) {
        const node *parent = &plan->nodes[child];
        part = add_node(plan, (node){
            .kind = REPEAT, .edges = parent->edges * passes, .depth = parent->depth + 1,
            .virtual_edges = parent->virtual_edges * passes,
            .as.repeat = { child, start, stride, row == SOURCE }
        });
        if (part == NONE)
            return false;
    }
    loser->path = row == SOURCE ? concat(plan, loser->path, part)
                               : concat(plan, part, loser->path);
    return loser->path != NONE;
}

static void remove_label(label *labels, enum row row, size_t *tail, size_t id)
{
    link entry = labels[id].links[row];
    if (entry.prev != NONE)
        labels[entry.prev].links[row].next = entry.next;
    if (entry.next != NONE)
        labels[entry.next].links[row].prev = entry.prev;
    else
        *tail = entry.prev;
}

static void insert_after(label *labels, enum row row, size_t *tail, size_t at, size_t id)
{
    size_t next = labels[at].links[row].next;
    labels[id].links[row] = (link){ at, next };
    labels[at].links[row].next = id;
    if (next != NONE)
        labels[next].links[row].prev = id;
    else
        *tail = id;
}

static bool contract_phase(ir_plan *plan, label *labels, size_t tails[2], enum row row,
                           size_t *active, size_t threshold)
{
    enum row other = row == SOURCE ? DESTINATION : SOURCE;
    size_t winner = tails[row];
    size_t width = labels[winner].width;
    size_t pass_width = 0;
    for (size_t i = tails[other]; i != winner && pass_width < width;
         i = labels[i].links[other].prev)
        pass_width += labels[i].width;

    if (pass_width < width) {
        /* Full passes restore the opposite row's order. */
        size_t passes = (width - 1) / pass_width;
        if (threshold)
            passes = min_size(passes, ceil_div(*active - threshold, pass_width));
        size_t end = width;
        for (size_t i = tails[other]; i != winner; i = labels[i].links[other].prev) {
            end -= labels[i].width;
            size_t start = row == SOURCE ? end : end - (passes - 1) * pass_width;
            if (!extend_path(plan, &labels[i], &labels[winner], row, start, pass_width, passes))
                return false;
        }
        labels[winner].width -= passes * pass_width;
        *active -= passes * pass_width;
    }

    /* At most one partial pass remains in this phase. */
    while (*active > threshold && labels[winner].width > labels[tails[other]].width) {
        size_t loser = tails[other];
        labels[winner].width -= labels[loser].width;
        *active -= labels[loser].width;
        if (!extend_path(plan, &labels[loser], &labels[winner], row, labels[winner].width, 0, 1))
            return false;
        remove_label(labels, other, &tails[other], loser);
        insert_after(labels, other, &tails[other], winner, loser);
    }
    return true;
}

static ir_status reduce(ir_plan *plan, label *labels, size_t count, size_t threshold)
{
    range *order = array_alloc(count, sizeof(*order));
    plan->groups = array_alloc(count, sizeof(*plan->groups));
    if (!order || !plan->groups) {
        free(order);
        return IR_NOMEM;
    }
    size_t tails[2];
    for (int row = SOURCE; row <= DESTINATION; ++row) {
        for (size_t i = 0; i < count; ++i) {
            ir_move move = labels[i].move;
            order[i] = (range){ row == SOURCE ? move.src : move.dst, 0, i };
        }
        sort_ranges(order, count);
        for (size_t i = 0; i < count; ++i) {
            size_t prev = i ? order[i - 1].label : NONE;
            size_t next = i + 1 < count ? order[i + 1].label : NONE;
            labels[order[i].label].links[row] = (link){ prev, next };
        }
        tails[row] = order[count - 1].label;
    }
    free(order);
    size_t active = 0;
    for (size_t i = 0; i < count; ++i) {
        active += labels[i].width;
        labels[i].path = add_node(plan, (node){
            .kind = LEAF, .edges = 1, .depth = 1,
            .virtual_edges = labels[i].virtual_edge, .as.leaf = labels[i].move
        });
        if (labels[i].path == NONE)
            return IR_NOMEM;
    }

    /* Both rows cover the same active prefix. Physical addresses live in leaves. */
    while (active > threshold) {
        size_t a = tails[SOURCE], b = tails[DESTINATION];
        if (a == b) {
            plan->groups[plan->group_count++] = (group){ labels[a].width, labels[a].path };
            active -= labels[a].width;
            remove_label(labels, SOURCE, &tails[SOURCE], a);
            remove_label(labels, DESTINATION, &tails[DESTINATION], a);
        } else if (labels[a].width == labels[b].width) {
            active -= labels[a].width;
            labels[b].path = concat(plan, labels[b].path, labels[a].path);
            if (labels[b].path == NONE)
                return IR_NOMEM;
            remove_label(labels, SOURCE, &tails[SOURCE], a);
            remove_label(labels, DESTINATION, &tails[DESTINATION], b);
            insert_after(labels, DESTINATION, &tails[DESTINATION], a, b);
            remove_label(labels, DESTINATION, &tails[DESTINATION], a);
        } else {
            enum row winner = labels[a].width > labels[b].width ? SOURCE : DESTINATION;
            if (!contract_phase(plan, labels, tails, winner, &active, threshold))
                return IR_NOMEM;
        }
    }
    if (active) {
        plan->active = array_alloc(count - plan->group_count, sizeof(*plan->active));
        if (!plan->active)
            return IR_NOMEM;
        for (size_t i = tails[SOURCE]; i != NONE; i = labels[i].links[SOURCE].prev)
            plan->active[plan->active_count++] = (group){ labels[i].width, labels[i].path };
    }
    return IR_OK;
}

static ir_status build_plan(ir_plan *plan, const ir_move *moves, size_t count,
                             size_t threshold, size_t final_threshold, bool lower_waves)
{
    if (count > (size_t)PTRDIFF_MAX / (8 * sizeof(range)))
        return IR_NOMEM;
    for (size_t i = 0; i < count; ++i) {
        ir_move move = moves[i];
        if (!move.length || move.length > plan->buffer_size ||
            move.src > plan->buffer_size - move.length ||
            move.dst > plan->buffer_size - move.length)
            return IR_INVALID;
    }
    bool shortcut = !plan->parallel && !plan->first_return;
    if (count == 1 && shortcut) {
        if (moves[0].src != moves[0].dst)
            plan->direct = moves[0];
        return IR_OK;
    }
    range *ranges = array_alloc(6 * count, sizeof(*ranges));
    label *labels = NULL;
    if (!ranges)
        return IR_NOMEM;
    range *src = ranges;
    range *dst = src + count;
    range *src_only = dst + count;
    range *dst_only = src_only + 2 * count;
    for (size_t i = 0; i < count; ++i) {
        ir_move move = moves[i];
        src[i] = (range){ move.src, move.src + move.length, i };
        dst[i] = (range){ move.dst, move.dst + move.length, i };
    }
    sort_ranges(src, count);
    sort_ranges(dst, count);
    ir_status status = IR_INVALID;
    if (!disjoint(src, count) || !disjoint(dst, count))
        goto done;

    size_t real = 0, destinations = 0;
    for (size_t i = 0; i < count; ++i) {
        ir_move from = moves[src[i].label], to = moves[dst[i].label];
        if (from.src != from.dst)
            src[real++] = src[i];
        if (to.src != to.dst)
            dst[destinations++] = dst[i];
    }
    status = IR_OK;
    if (!real)
        goto done;
    if (real == 1 && shortcut) {
        plan->direct = moves[src[0].label];
        goto done;
    }
    if (shortcut && IR_ROTATION_FAST_PATH && real == 2 &&
        find_rotation(moves[src[0].label], moves[src[1].label], &plan->rotate))
        goto done;

    size_t ns = difference(src, dst, real, src_only);
    size_t nd = difference(dst, src, real, dst_only);
    plan->partial = nd != 0;
    /* Each virtual label consumes at least one of the two remaining pieces. */
    labels = array_alloc(real + ns + nd, sizeof(*labels));
    if (!labels) {
        status = IR_NOMEM;
        goto done;
    }
    size_t used = 0;
    for (size_t i = 0; i < real; ++i) {
        ir_move move = moves[src[i].label];
        labels[used++] = make_label(move, false);
        if (plan->parallel)
            plan->parallel_stats.moved_bytes += move.length;
    }
    size_t s = 0, d = 0, used_s = 0, used_d = 0;
    while (d < nd) {
        size_t terminal = dst_only[d].start + used_d;
        size_t start = src_only[s].start + used_s;
        size_t length = min_size(dst_only[d].end - terminal, src_only[s].end - start);
        labels[used++] = make_label((ir_move){ terminal, start, length }, true);
        used_d += length;
        used_s += length;
        if (terminal + length == dst_only[d].end) {
            ++d;
            used_d = 0;
        }
        if (start + length == src_only[s].end) {
            ++s;
            used_s = 0;
        }
    }
    status = reduce(plan, labels, used, plan->partial ? final_threshold : threshold);
    free(labels);
    if (status == IR_OK && lower_waves)
        plan_reverse_waves(plan, moves, dst, real, dst_only, nd);

done:
    free(ranges);
    return status;
}

/* Certify a complete modular rotation using the bounds of the closed groups.
 * Every edge must be congruent to the same translation, and the disjoint
 * groups must cover the whole address interval. */
static modular_layout find_modular_layout(const ir_plan *plan)
{
    size_t low = SIZE_MAX, high = 0, forward = 0, backward = 0, volume = 0;
    for (size_t i = 0; i < plan->group_count; ++i) {
        group g = plan->groups[i];
        const node *root = &plan->nodes[g.path];
        copy_shape shape = root->copy;
        if (g.width > shape.lanes || !matching_step(forward, shape.forward) ||
            !matching_step(backward, shape.backward))
            return (modular_layout){ 0 };
        low = min_size(low, shape.low);
        high = max_size(high, shape.high + (g.width - 1));
        forward = max_size(forward, shape.forward);
        backward = max_size(backward, shape.backward);
        volume += root->edges * g.width;
    }
    if (!forward || !backward || forward > SIZE_MAX - backward)
        return (modular_layout){ 0 };
    size_t period = forward + backward;
    if (volume != period || high - low != period - 1)
        return (modular_layout){ 0 };
    size_t orbit = plan->nodes[plan->groups[0].path].edges;
    return (modular_layout){ low, period, forward, period / orbit };
}

static ir_status build(ir_plan **out, size_t buffer_size, const ir_move *moves, size_t count,
                       bool parallel)
{
    if (!out)
        return IR_INVALID;
    *out = NULL;
    if (count && !moves)
        return IR_INVALID;
    ir_plan *plan = calloc(1, sizeof(*plan));
    if (!plan)
        return IR_NOMEM;
    plan->buffer_size = buffer_size;
    plan->parallel = parallel;

    ir_status status = count ? build_plan(plan, moves, count, 0, 0, !parallel) : IR_OK;
    if (status != IR_OK) {
        ir_plan_destroy(plan);
        return status;
    }
    plan->bulk = find_modular_layout(plan);
    if (parallel) {
        size_t longest = longest_open_path(plan);
        for (size_t i = 0; i < plan->group_count; ++i) {
            const node *root = &plan->nodes[plan->groups[i].path];
            if (!root->virtual_edges)
                longest = max_size(longest, root->edges);
        }
        plan->parallel_stats.longest_component = longest;
        plan->parallel_stats.max_segment_length = longest;
    }
    *out = plan;
    return IR_OK;
}

ir_status ir_plan_build(ir_plan **out, size_t buffer_size, const ir_move *moves, size_t count)
{
    return build(out, buffer_size, moves, count, false);
}

ir_status ir_plan_build_parallel(ir_plan **out, size_t buffer_size,
                                 const ir_move *moves, size_t count)
{
    return build(out, buffer_size, moves, count, true);
}

void ir_plan_destroy(ir_plan *plan)
{
    if (plan) {
        free(plan->wave_copies);
        free(plan->nodes);
        free(plan->groups);
        free(plan->active);
        free(plan);
    }
}

static void add_count(ir_stage_stats *stats, uintmax_t *total, uintmax_t n, uintmax_t width)
{
    if (width && n > (UINTMAX_MAX - *total) / width) {
        *total = UINTMAX_MAX;
        stats->counts_saturated = 1;
    } else {
        *total += n * width;
    }
}

static void count_stage(ir_staged_plan *plan, const ir_plan *stage, size_t unit)
{
    ir_stage_stats *stats = &plan->stats;
    add_count(stats, &stats->records, stage->wave_copy_count, 1);
    add_count(stats, &stats->managed_ranges, stage->wave_copy_count, 1);
    stats->waves += stage->wave_count;
    for (size_t i = 0; i < stage->wave_copy_count; ++i)
        add_count(stats, &stats->managed_writes, stage->wave_copies[i].length, 1);
    add_count(stats, &stats->records, stage->node_count + stage->group_count + stage->active_count, 1);
    stats->cycle_groups += stage->group_count;
    for (size_t i = 0; i < stage->group_count; ++i) {
        group g = stage->groups[i];
        const node *path = &stage->nodes[g.path];
        size_t real = path->edges - path->virtual_edges;
        add_count(stats, &stats->managed_writes, real, g.width);
        add_count(stats, &stats->managed_ranges, real, g.width / unit);
    }
    for (size_t i = 0; i < stage->active_count; ++i) {
        group g = stage->active[i];
        const node *path = &stage->nodes[g.path];
        if (!stage->terminal && path->edges == 1)
            continue;
        size_t slices = stage->terminal ? 1 : ceil_div(g.width, plan->capacity);
        size_t width = min_size(g.width, plan->capacity);
        size_t real = path->edges - path->virtual_edges;
        add_count(stats, &stats->scratch_saves, slices, 1);
        add_count(stats, &stats->scratch_writes, g.width, 1);
        add_count(stats, &stats->managed_writes, real, g.width);
        add_count(stats, &stats->managed_ranges, real, slices);
        if (stage->terminal)
            stats->final_snapshot_bytes += g.width;
        else
            stats->peak_scratch_bytes = max_size(stats->peak_scratch_bytes, width);
    }
    if (stage->terminal) {
        stats->active_paths = stage->active_count;
        stats->peak_scratch_bytes = max_size(stats->peak_scratch_bytes, stats->final_snapshot_bytes);
    }
}

void ir_staged_plan_destroy(ir_staged_plan *plan)
{
    if (plan) {
        for (size_t i = 0; i < plan->stats.stages; ++i)
            ir_plan_destroy(plan->stages[i]);
        free(plan->stages);
        free(plan);
    }
}

static ir_status build_staged(ir_staged_plan **out, size_t buffer_size,
                              const ir_move *moves, size_t count,
                              const ir_stage_options *options, bool lower_waves)
{
    if (!out)
        return IR_INVALID;
    *out = NULL;
    if (!options || !options->unit_bytes || (count && !moves) ||
        (options->threshold_count && !options->thresholds))
        return IR_INVALID;
    if (count > (size_t)PTRDIFF_MAX / (8 * sizeof(range)))
        return IR_NOMEM;
    size_t unit = options->unit_bytes;
    size_t capacity = options->scratch_bytes - options->scratch_bytes % unit;
    size_t intermediate = capacity ? options->threshold_count : 0;
    if (intermediate >= SIZE_MAX / sizeof(ir_plan *))
        return IR_NOMEM;
    size_t previous = 0;
    for (size_t i = 0; i < intermediate; ++i) {
        size_t threshold = options->thresholds[i];
        if (threshold % unit || threshold <= capacity || (i && threshold >= previous))
            return IR_INVALID;
        previous = threshold;
    }
    for (size_t i = 0; i < count; ++i) {
        if (moves[i].src % unit || moves[i].dst % unit || moves[i].length % unit)
            return IR_INVALID;
    }

    ir_staged_plan *plan = calloc(1, sizeof(*plan));
    if (!plan)
        return IR_NOMEM;
    plan->buffer_size = buffer_size;
    plan->capacity = capacity;
    plan->stages = array_alloc(intermediate + 1, sizeof(*plan->stages));
    ir_move *residual = NULL;
    ir_status status = IR_NOMEM;
    if (!plan->stages)
        goto fail;

    const ir_move *input = moves;
    size_t input_count = count;
    for (size_t i = 0; i <= intermediate; ++i) {
        ir_plan *stage = calloc(1, sizeof(*stage));
        if (!stage) {
            status = IR_NOMEM;
            goto fail;
        }
        plan->stages[plan->stats.stages++] = stage;
        stage->first_return = true;
        stage->buffer_size = buffer_size;
        stage->terminal = i == intermediate;
        size_t threshold = stage->terminal ? capacity : options->thresholds[i];
        status = input_count ? build_plan(stage, input, input_count, threshold, capacity, lower_waves) : IR_OK;
        if (status != IR_OK)
            goto fail;
        if (!i) {
            for (size_t j = 0; j < count; ++j) {
                if (moves[j].src != moves[j].dst)
                    plan->stats.moved_bytes += moves[j].length;
            }
        }
        stage->terminal |= stage->partial;
        plan->depth = max_size(plan->depth, stage->depth);
        count_stage(plan, stage, unit);
        if (stage->terminal || !stage->active_count)
            break;
        if (!residual) {
            residual = array_alloc(stage->active_count, sizeof(*residual));
            if (!residual) {
                status = IR_NOMEM;
                goto fail;
            }
        }
        input_count = 0;
        for (size_t j = 0; j < stage->active_count; ++j) {
            group g = stage->active[j];
            const node *path = &stage->nodes[g.path];
            if (path->first_src != path->last_dst)
                residual[input_count++] = (ir_move){ path->first_src, path->last_dst, g.width };
        }
        if (!input_count)
            break;
        input = residual;
    }
    free(residual);
    *out = plan;
    return IR_OK;

fail:
    free(residual);
    ir_staged_plan_destroy(plan);
    return status;
}

ir_status ir_staged_plan_build(ir_staged_plan **out, size_t buffer_size,
                               const ir_move *moves, size_t count,
                               const ir_stage_options *options)
{
    return build_staged(out, buffer_size, moves, count, options, true);
}

ir_status ir_staged_plan_build_paper(ir_staged_plan **out, size_t buffer_size,
                                     const ir_move *moves, size_t count,
                                     const ir_stage_options *options)
{
    return build_staged(out, buffer_size, moves, count, options, false);
}

ir_stage_stats ir_staged_plan_get_stats(const ir_staged_plan *plan)
{
    return plan ? plan->stats : (ir_stage_stats){ 0 };
}

ir_plan_stats ir_plan_get_stats(const ir_plan *plan)
{
    if (!plan)
        return (ir_plan_stats){ 0, 0 };
    size_t records = plan->wave_copy_count + plan->node_count + plan->group_count;
    if (plan->direct.length || plan->rotate.left)
        ++records;
    return (ir_plan_stats){ records, plan->wave_count };
}

ir_parallel_stats ir_plan_get_parallel_stats(const ir_plan *plan)
{
    return plan ? plan->parallel_stats : (ir_parallel_stats){ 0 };
}

static size_t open_cuts(size_t length, size_t limit)
{
    return length ? (length - 1) / limit : 0;
}

/* Section 6.3 counts only runs bracketed by virtual edges inside each node.
 * The two ends of each group are joined separately. All counts are bounded
 * by the number of real edges they describe. */
static size_t staging_cost(const ir_plan *plan, size_t limit, size_t *costs)
{
    if (costs) {
        for (size_t i = 0; i < plan->node_count; ++i) {
            const node *n = &plan->nodes[i];
            size_t count = 0;
            if (n->virtual_edges && n->kind == CONCAT) {
                size_t a = n->as.concat.first, b = n->as.concat.second;
                count = costs[a] + costs[b];
                if (plan->nodes[a].virtual_edges && plan->nodes[b].virtual_edges)
                    count += open_cuts(plan->nodes[a].real_suffix + plan->nodes[b].real_prefix, limit);
            } else if (n->virtual_edges && n->kind == REPEAT) {
                size_t child = n->as.repeat.child;
                const node *part = &plan->nodes[child];
                size_t times = n->edges / part->edges;
                count = times * costs[child] +
                        (times - 1) * open_cuts(part->real_suffix + part->real_prefix, limit);
            }
            costs[i] = count;
        }
    }

    size_t total = 0;
    for (size_t i = 0; i < plan->group_count; ++i) {
        group g = plan->groups[i];
        const node *root = &plan->nodes[g.path];
        size_t count = 0;
        if (root->virtual_edges)
            count = costs[g.path] + open_cuts(root->real_suffix + root->real_prefix, limit);
        else if (root->edges > limit)
            count = ceil_div(root->edges, limit);
        total += g.width * count;
    }
    return total;
}

ir_status ir_plan_configure_parallel(ir_plan *plan, size_t scratch_budget,
                                     size_t extra_write_budget)
{
    if (!plan || !plan->parallel)
        return IR_INVALID;
    size_t budget = min_size(scratch_budget, extra_write_budget);
    size_t upper = plan->parallel_stats.longest_component;
    size_t need = 0;
    if (budget && upper > 1) {
        size_t *costs = NULL;
        if (longest_open_path(plan)) {
            costs = array_alloc(plan->node_count, sizeof(*costs));
            if (!costs)
                return IR_NOMEM;
        }
        size_t lower = 1;
        while (lower < upper) {
            size_t mid = lower + (upper - lower) / 2;
            if (staging_cost(plan, mid, costs) <= budget)
                upper = mid;
            else
                lower = mid + 1;
        }
        need = staging_cost(plan, upper, costs);
        free(costs);
    }
    plan->parallel_stats.max_segment_length = upper;
    plan->parallel_stats.scratch_bytes = need;
    return IR_OK;
}

/* Visit edge ranks [lo, hi) in reverse. Each stack entry is a pending subtree
 * or the remaining prefix of a repetition. Storage depends on DAG depth. */
typedef struct {
    size_t node, offset, lo, hi;
} frame;

static void copy_leaf(unsigned char *buffer, const node *leaf, size_t offset, size_t width)
{
    ir_move move = leaf->as.leaf;
    memmove(buffer + move.dst + offset, buffer + move.src + offset, width);
}

static bool copy_translation(unsigned char *buffer, const node *n, frame f, size_t width)
{
    copy_shape shape = n->copy;
    if (f.hi - f.lo < 2 || f.offset > shape.lanes || width > shape.lanes - f.offset)
        return false;

    /* Each rank window covers adjacent slices because width is the step. */
    size_t first = shape.first_src + f.offset;
    size_t bytes = (f.hi - f.lo) * width;
    if (shape.forward) {
        size_t src = first + f.lo * width;
        memmove(buffer + src + width, buffer + src, bytes);
    } else {
        size_t src = first - (f.hi - 1) * width;
        memmove(buffer + src - width, buffer + src, bytes);
    }
    return true;
}

static void copy_reverse(const ir_plan *plan, unsigned char *buffer, frame *stack,
                         frame root, size_t width)
{
    if (root.lo == root.hi)
        return;
    size_t used = 0;
    stack[used++] = root;
    while (used) {
        frame f = stack[--used];
        const node *n = &plan->nodes[f.node];
        if (n->kind == LEAF) {
            if (!n->virtual_edges)
                copy_leaf(buffer, n, f.offset, width);
        } else if (n->bulk_width == width && copy_translation(buffer, n, f, width)) {
            continue;
        } else if (n->kind == CONCAT) {
            size_t first = n->as.concat.first;
            size_t mid = plan->nodes[first].edges;
            /* Push the earlier child first so the later child executes first. */
            if (f.lo < mid)
                stack[used++] = (frame){ first, f.offset, f.lo, min_size(f.hi, mid) };
            if (f.hi > mid)
                stack[used++] = (frame){ n->as.concat.second, f.offset,
                                        f.lo > mid ? f.lo - mid : 0, f.hi - mid };
        } else {
            size_t child = n->as.repeat.child;
            const node *part = &plan->nodes[child];
            size_t index = (f.hi - 1) / part->edges;
            size_t base = index * part->edges;
            if (f.lo < base)
                stack[used++] = (frame){ f.node, f.offset, f.lo, base };
            stack[used++] = (frame){ child, f.offset + repeat_offset(n, index),
                                    f.lo > base ? f.lo - base : 0, f.hi - base };
        }
    }
}

static size_t virtual_rank(const ir_plan *plan, size_t id, size_t index)
{
    size_t rank = 0;
    for (;;) {
        const node *n = &plan->nodes[id];
        if (n->kind == LEAF)
            return rank;
        if (n->kind == REPEAT) {
            id = n->as.repeat.child;
            const node *part = &plan->nodes[id];
            rank += (index / part->virtual_edges) * part->edges;
            index %= part->virtual_edges;
        } else {
            size_t first = n->as.concat.first;
            if (index < plan->nodes[first].virtual_edges) {
                id = first;
            } else {
                index -= plan->nodes[first].virtual_edges;
                rank += plan->nodes[first].edges;
                id = n->as.concat.second;
            }
        }
    }
}

static ir_move edge_at_rank(const ir_plan *plan, size_t id, size_t rank, size_t offset)
{
    for (;;) {
        const node *n = &plan->nodes[id];
        if (n->kind == LEAF) {
            ir_move move = n->as.leaf;
            return (ir_move){ move.src + offset, move.dst + offset, 0 };
        }
        if (n->kind == CONCAT) {
            id = n->as.concat.first;
            size_t first_edges = plan->nodes[id].edges;
            if (rank >= first_edges) {
                rank -= first_edges;
                id = n->as.concat.second;
            }
        } else {
            id = n->as.repeat.child;
            size_t child_edges = plan->nodes[id].edges;
            offset += repeat_offset(n, rank / child_edges);
            rank %= child_edges;
        }
    }
}

static void swap_cycle_pair(unsigned char *restrict a, unsigned char *restrict b, size_t width)
{
    while (width >= sizeof(size_t)) {
        size_t saved;
        memcpy(&saved, a, sizeof(saved));
        memcpy(a, b, sizeof(saved));
        memcpy(b, &saved, sizeof(saved));
        a += sizeof(saved);
        b += sizeof(saved);
        width -= sizeof(saved);
    }
    while (width) {
        unsigned char saved = *a;
        *a++ = *b;
        *b++ = saved;
        --width;
    }
}

static void execute_closed(const ir_plan *plan, unsigned char *buffer, frame *stack,
                           group g, size_t offset)
{
    ir_move first = edge_at_rank(plan, g.path, 0, 0);
    size_t edges = plan->nodes[g.path].edges;
    if (edges == 2) {
        /* The two ranges belong to disjoint positions in a group of swaps. */
        swap_cycle_pair(buffer + first.src + offset, buffer + first.dst + offset, g.width);
        return;
    }
    size_t end = offset + g.width;
    while (offset < end) {
        size_t saved;
        size_t width = min_size(end - offset, sizeof(saved));
        memcpy(&saved, buffer + first.src + offset, width);
        copy_reverse(plan, buffer, stack, (frame){ g.path, offset, 1, edges }, width);
        memcpy(buffer + first.dst + offset, &saved, width);
        offset += width;
    }
}

static inline void rotate_chunk(unsigned char *left_src, unsigned char *left_dst,
                                unsigned char *right_src, unsigned char *right_dst, size_t width)
{
    size_t saved;
    memcpy(&saved, right_src, width);
    memmove(left_dst, left_src, width);
    memcpy(right_dst, &saved, width);
}

static void execute_rotation(unsigned char *buffer, rotation r)
{
    unsigned char *base = buffer + r.base;
    const size_t word = sizeof(size_t);
    size_t middle;

    if (r.left <= word) {
        memcpy(&middle, base, r.left);
        memmove(base, base + r.left, r.right);
        memcpy(base + r.right, &middle, r.left);
    } else if (r.right <= word) {
        memcpy(&middle, base + r.left, r.right);
        memmove(base + r.right, base, r.left);
        memcpy(base, &middle, r.right);
    } else if (r.left > r.right) {
        /* [P M Q] -> [Q P M]. P can overwrite earlier slices of Q, so move
         * from the front after reading the current slice of Q. */
        size_t extra = r.left - r.right;
        memcpy(&middle, base + r.right, extra);
        size_t i = 0;
        for (; r.right - i >= word; i += word)
            rotate_chunk(base + i, base + r.right + i, base + r.left + i, base + i, word);
        if (i < r.right)
            rotate_chunk(base + i, base + r.right + i, base + r.left + i, base + i, r.right - i);
        memcpy(base + 2 * r.right, &middle, extra);
    } else {
        /* [P M Q] -> [M Q P]. Q can overwrite later slices of P, so move
         * from the back after reading the current slice of P. */
        size_t extra = r.right - r.left;
        memcpy(&middle, base + r.left, extra);
        size_t i = r.left;
        while (i >= word) {
            i -= word;
            rotate_chunk(base + i, base + r.right + i, base + r.right + i, base + extra + i, word);
        }
        if (i)
            rotate_chunk(base, base + r.right, base + r.right, base + extra, i);
        memcpy(base, &middle, extra);
    }
}

static void execute_waves(const ir_plan *plan, unsigned char *bytes)
{
    for (size_t i = 0; i < plan->wave_copy_count; ++i) {
        ir_move move = plan->wave_copies[i];
        memmove(bytes + move.dst, bytes + move.src, move.length);
    }
}

static void execute_groups(const ir_plan *plan, unsigned char *bytes, frame *stack)
{
    for (size_t i = 0; i < plan->group_count; ++i) {
        group g = plan->groups[i];
        const node *root = &plan->nodes[g.path];
        if (root->virtual_edges) {
            if (plan->wave_copy_count)
                continue;
            /* Cut at a virtual edge and copy in sink-first order. */
            size_t cut = virtual_rank(plan, g.path, 0);
            copy_reverse(plan, bytes, stack, (frame){ g.path, 0, 0, cut }, g.width);
            copy_reverse(plan, bytes, stack, (frame){ g.path, 0, cut + 1, root->edges }, g.width);
        } else {
            execute_closed(plan, bytes, stack, g, 0);
        }
    }
}

ir_status ir_plan_execute(const ir_plan *plan, void *buffer, size_t buffer_size)
{
    if (!plan || buffer_size < plan->buffer_size)
        return IR_INVALID;
    if (!plan->direct.length && !plan->rotate.left && !plan->wave_copy_count && !plan->group_count)
        return IR_OK;
    if (!buffer)
        return IR_INVALID;
    unsigned char *bytes = buffer;
    if (plan->direct.length) {
        ir_move move = plan->direct;
        memmove(bytes + move.dst, bytes + move.src, move.length);
        return IR_OK;
    }
    if (plan->rotate.left) {
        execute_rotation(bytes, plan->rotate);
        return IR_OK;
    }

    frame *stack = NULL;
    if (plan->group_count) {
        stack = array_alloc(plan->depth, sizeof(*stack));
        if (!stack)
            return IR_NOMEM;
    }
    execute_waves(plan, bytes);
    execute_groups(plan, bytes, stack);
    free(stack);
    return IR_OK;
}

static void execute_terminal(const ir_plan *stage, unsigned char *bytes,
                              unsigned char *scratch, frame *stack)
{
    size_t offset = 0;
    /* The active domain partitions the saved starts. All saves precede the
     * first write to a path because its endpoint can be another path's start. */
    for (size_t i = 0; i < stage->active_count; ++i) {
        group g = stage->active[i];
        const node *path = &stage->nodes[g.path];
        memcpy(scratch + offset, bytes + path->first_src, g.width);
        offset += g.width;
    }
    offset = 0;
    for (size_t i = 0; i < stage->active_count; ++i) {
        group g = stage->active[i];
        const node *path = &stage->nodes[g.path];
        copy_reverse(stage, bytes, stack, (frame){ g.path, 0, 1, path->edges }, g.width);
        if (!path->first_virtual)
            memcpy(bytes + path->first_dst, scratch + offset, g.width);
        offset += g.width;
    }
}

static void execute_intermediate(const ir_plan *stage, unsigned char *bytes,
                                  unsigned char *scratch, size_t capacity, frame *stack)
{
    for (size_t i = 0; i < stage->active_count; ++i) {
        group g = stage->active[i];
        const node *path = &stage->nodes[g.path];
        if (path->edges == 1)
            continue;
        for (size_t offset = 0; offset < g.width;) {
            size_t width = min_size(capacity, g.width - offset);
            memcpy(scratch, bytes + path->last_src + offset, width);
            copy_reverse(stage, bytes, stack, (frame){ g.path, offset, 0, path->edges - 1 }, width);
            /* Leave the pending endpoint value at this slice's original start. */
            memcpy(bytes + path->first_src + offset, scratch, width);
            offset += width;
        }
    }
}

ir_status ir_staged_plan_execute(const ir_staged_plan *plan, void *buffer, size_t buffer_size,
                                 void *scratch, size_t scratch_size)
{
    if (!plan || buffer_size < plan->buffer_size)
        return IR_INVALID;
    if (!plan->stats.moved_bytes)
        return IR_OK;
    size_t required = plan->stats.peak_scratch_bytes;
    if (!buffer || (required && (!scratch || scratch_size < required)))
        return IR_INVALID;
    frame *stack = plan->depth ? array_alloc(plan->depth, sizeof(*stack)) : NULL;
    if (plan->depth && !stack)
        return IR_NOMEM;
    unsigned char *bytes = buffer;
    for (size_t i = 0; i < plan->stats.stages; ++i) {
        const ir_plan *stage = plan->stages[i];
        execute_waves(stage, bytes);
        execute_groups(stage, bytes, stack);
        if (stage->terminal)
            execute_terminal(stage, bytes, scratch, stack);
        else
            execute_intermediate(stage, bytes, scratch, plan->capacity, stack);
    }
    free(stack);
    return IR_OK;
}

size_t ir_plan_bulk_scratch_bytes(const ir_plan *plan, size_t scratch_capacity,
                                  size_t extra_write_budget)
{
    if (!plan || !plan->bulk.period)
        return 0;
    size_t budget = min_size(scratch_capacity, extra_write_budget);
    /* A contiguous prefix meets every residue class of the rotation. */
    return budget >= plan->bulk.cycle_width ? min_size(budget, plan->bulk.period) : 0;
}

static void execute_bulk_rotation(unsigned char *bytes, modular_layout layout,
                                  unsigned char *scratch, size_t saved)
{
    size_t period = layout.period, forward = layout.forward, backward = period - forward;
    memcpy(scratch, bytes, saved);

    size_t start = 0, length = saved;
    while (length) {
        size_t dst = start;
        size_t src = dst >= forward ? dst - forward : dst + backward;
        size_t remaining = length, next_start = 0, next_length = 0;
        while (remaining) {
            size_t width = min_size(remaining, min_size(period - src, period - dst));
            if (src < saved) {
                /* This destination will be restored from scratch at the end. */
                width = min_size(width, saved - src);
            } else {
                /* The predecessor outside the staged prefix is still intact.
                 * Its address becomes a safe destination in the next wave. */
                memmove(bytes + dst, bytes + src, width);
                if (!next_length)
                    next_start = src;
                next_length += width;
            }
            remaining -= width;
            dst += width;
            src += width;
            if (dst == period)
                dst = 0;
            if (src == period)
                src = 0;
        }
        /* The source arc has length at most saved. Its portion outside
         * [0, saved) is one nonwrapping interval, even if the arc wraps. */
        start = next_start;
        length = next_length;
    }

    size_t tail = min_size(saved, backward);
    memcpy(bytes + forward, scratch, tail);
    if (saved > tail)
        memcpy(bytes, scratch + tail, saved - tail);
}

static void execute_single_rotation_cycle(unsigned char *bytes, modular_layout layout)
{
    size_t forward = layout.forward, backward = layout.period - forward;
    unsigned char saved = bytes[0];
    size_t dst = 0;
    for (size_t src = backward; src; src = src >= forward ? src - forward : src + backward) {
        bytes[dst] = bytes[src];
        dst = src;
    }
    bytes[dst] = saved;
}

static void execute_word_rotation_cycles(unsigned char *bytes, modular_layout layout)
{
    size_t forward = layout.forward, backward = layout.period - forward;
    size_t width = layout.cycle_width, saved;
    memcpy(&saved, bytes, width);
    size_t dst = 0;
    for (size_t src = backward; src; src = src >= forward ? src - forward : src + backward) {
        memcpy(bytes + dst, bytes + src, width);
        dst = src;
    }
    memcpy(bytes + dst, &saved, width);
}

ir_status ir_plan_execute_bulk(const ir_plan *plan, void *buffer, size_t buffer_size,
                               void *scratch, size_t scratch_size, size_t extra_write_budget)
{
    if (!plan || buffer_size < plan->buffer_size)
        return IR_INVALID;
    size_t saved = ir_plan_bulk_scratch_bytes(plan, scratch_size, extra_write_budget);
    if (!saved && (!plan->bulk.cycle_width || plan->bulk.cycle_width > sizeof(size_t)))
        return ir_plan_execute(plan, buffer, buffer_size);
    if (!buffer || (saved && !scratch))
        return IR_INVALID;
    unsigned char *bytes = buffer;
    if (saved)
        execute_bulk_rotation(bytes + plan->bulk.base, plan->bulk, scratch, saved);
    else if (plan->bulk.cycle_width == 1)
        execute_single_rotation_cycle(bytes + plan->bulk.base, plan->bulk);
    else
        execute_word_rotation_cycles(bytes + plan->bulk.base, plan->bulk);
    return IR_OK;
}

static size_t advance_rank(size_t rank, size_t length, size_t edges)
{
    size_t tail = edges - rank;
    return length < tail ? rank + length : length - tail;
}

static void copy_segment_reverse(const ir_plan *plan, unsigned char *buffer, frame *stack,
                                 size_t path, size_t rank, size_t length,
                                 size_t offset, size_t width)
{
    size_t tail = min_size(length, plan->nodes[path].edges - rank);
    copy_reverse(plan, buffer, stack, (frame){ path, offset, 0, length - tail }, width);
    copy_reverse(plan, buffer, stack, (frame){ path, offset, rank, rank + tail }, width);
}

typedef struct {
    size_t path, start, length, offset, width, scratch_at;
    bool whole_cycle;
} segment_job;

/* Enumerate one component and one segment at a time. Each job is a contiguous
 * lane slice, so wide groups can use bulk copies as well as multiple workers. */
typedef struct {
    const ir_plan *plan;
    size_t workers;
    size_t next_group, next_virtual, first_virtual, previous_virtual;
    group component_group;
    size_t next_rank, segment_count, segments_left, base_length, remainder, carry;
    bool component_is_cycle;
    segment_job segment;
    size_t next_lane, lane_chunk, scratch_used;
} segment_cursor;

static bool next_component(segment_cursor *cursor, bool staging)
{
    const ir_plan *plan = cursor->plan;
    size_t limit = plan->parallel_stats.max_segment_length;
    while (cursor->next_group < plan->group_count) {
        group g = plan->groups[cursor->next_group];
        const node *root = &plan->nodes[g.path];
        bool cycle = root->virtual_edges == 0;
        size_t longest = cycle ? root->edges : max_size(root->longest_real,
                                                        root->real_prefix + root->real_suffix);
        if (staging && longest <= limit) {
            ++cursor->next_group;
            continue;
        }

        size_t start = 0, length = root->edges;
        if (cycle) {
            ++cursor->next_group;
        } else {
            if (!cursor->next_virtual) {
                cursor->first_virtual = virtual_rank(plan, g.path, 0);
                cursor->previous_virtual = cursor->first_virtual;
            }
            size_t previous = cursor->previous_virtual;
            size_t next;
            if (++cursor->next_virtual == root->virtual_edges) {
                next = cursor->first_virtual;
                cursor->next_virtual = 0;
                ++cursor->next_group;
            } else {
                next = virtual_rank(plan, g.path, cursor->next_virtual);
            }
            cursor->previous_virtual = next;
            start = advance_rank(previous, 1, root->edges);
            length = next >= start ? next - start : root->edges - start + next;
        }

        size_t count = ceil_div(length, limit);
        if (staging && count == 1)
            continue;
        cursor->component_group = g;
        cursor->component_is_cycle = cycle;
        cursor->next_rank = start;
        cursor->segment_count = cursor->segments_left = count;
        cursor->base_length = length / count;
        cursor->remainder = length % count;
        cursor->carry = 0;
        /* Extra lane slices help when there are few segments to distribute. */
        cursor->lane_chunk = ceil_div(g.width, ceil_div(cursor->workers, count));
        return true;
    }
    return false;
}

static bool next_segment(segment_cursor *cursor, bool staging, segment_job *job)
{
    for (;;) {
        if (cursor->next_lane < cursor->segment.width) {
            size_t lane = cursor->next_lane;
            *job = cursor->segment;
            job->offset = lane;
            job->width = min_size(cursor->lane_chunk, job->width - lane);
            if (job->scratch_at != NONE)
                job->scratch_at += lane;
            cursor->next_lane += job->width;
            return true;
        }
        if (!cursor->segments_left && !next_component(cursor, staging))
            return false;

        /* The remainder accumulator generates floor(j*n/k) without j*n. */
        size_t length = cursor->base_length;
        size_t until_carry = cursor->segment_count - cursor->remainder;
        if (cursor->carry >= until_carry) {
            ++length;
            cursor->carry -= until_carry;
        } else {
            cursor->carry += cursor->remainder;
        }
        group g = cursor->component_group;
        bool cycle = cursor->component_is_cycle;
        bool paid = cycle ? cursor->segment_count > 1 : cursor->segments_left < cursor->segment_count;
        size_t start = cursor->next_rank;
        cursor->next_rank = advance_rank(start, length, cursor->plan->nodes[g.path].edges);
        --cursor->segments_left;
        if (staging && !paid)
            continue;

        cursor->segment = (segment_job){
            .path = g.path, .start = start, .length = length, .width = g.width,
            .scratch_at = paid ? cursor->scratch_used : NONE,
            .whole_cycle = cycle && cursor->segment_count == 1
        };
        if (paid)
            cursor->scratch_used += g.width;
        cursor->next_lane = 0;
    }
}

typedef struct {
    segment_cursor cursor;
    unsigned char *buffer;
    const unsigned char *scratch;
#if defined(IR_THREADS)
    mtx_t mutex;
    bool threaded;
#endif
} parallel_run;

typedef struct {
    parallel_run *run;
    frame *stack;
#if defined(IR_THREADS)
    thrd_t thread;
#endif
} parallel_worker;

static int execute_worker(void *argument)
{
    parallel_worker *worker = argument;
    parallel_run *run = worker->run;
    const ir_plan *plan = run->cursor.plan;
    for (;;) {
        segment_job job;
#if defined(IR_THREADS)
        if (run->threaded)
            mtx_lock(&run->mutex);
#endif
        bool available = next_segment(&run->cursor, false, &job);
#if defined(IR_THREADS)
        if (run->threaded)
            mtx_unlock(&run->mutex);
#endif
        if (!available)
            return 0;
        if (job.whole_cycle) {
            execute_closed(plan, run->buffer, worker->stack,
                           (group){ job.width, job.path }, job.offset);
        } else if (job.scratch_at == NONE) {
            copy_segment_reverse(plan, run->buffer, worker->stack, job.path, job.start,
                                 job.length, job.offset, job.width);
        } else {
            size_t rank = advance_rank(job.start, 1, plan->nodes[job.path].edges);
            copy_segment_reverse(plan, run->buffer, worker->stack, job.path, rank,
                                 job.length - 1, job.offset, job.width);
            ir_move first = edge_at_rank(plan, job.path, job.start, job.offset);
            memcpy(run->buffer + first.dst, run->scratch + job.scratch_at, job.width);
        }
    }
}

ir_status ir_plan_execute_parallel(const ir_plan *plan, void *buffer, size_t buffer_size,
                                   void *scratch, size_t scratch_size, size_t workers)
{
    if (!plan || !plan->parallel || buffer_size < plan->buffer_size || !workers)
        return IR_INVALID;
    if (!plan->parallel_stats.moved_bytes)
        return IR_OK;
    size_t required = plan->parallel_stats.scratch_bytes;
    if (!buffer || (required && (!scratch || scratch_size < required)))
        return IR_INVALID;

#if !defined(IR_THREADS)
    workers = 1;
#endif
    workers = min_size(workers, plan->parallel_stats.moved_bytes);
    if (workers > SIZE_MAX / plan->depth)
        return IR_NOMEM;
    frame *stacks = array_alloc(workers * plan->depth, sizeof(*stacks));
    parallel_worker *pool = array_alloc(workers, sizeof(*pool));
    ir_status status = IR_NOMEM;
    if (!stacks || !pool)
        goto done;

    unsigned char *bytes = buffer;
    unsigned char *staged = scratch;
    if (required) {
        segment_cursor cursor = { .plan = plan, .workers = 1 };
        segment_job job;
        /* Stage all boundary values before any worker can write the payload. */
        while (next_segment(&cursor, true, &job)) {
            if (cursor.scratch_used > required) {
                status = IR_INVALID;
                goto done;
            }
            ir_move first = edge_at_rank(plan, job.path, job.start, job.offset);
            memcpy(staged + job.scratch_at, bytes + first.src, job.width);
        }
        if (cursor.scratch_used != required) {
            status = IR_INVALID;
            goto done;
        }
    }

    parallel_run run = { .cursor = { .plan = plan, .workers = workers },
                         .buffer = bytes, .scratch = staged };
    pool[0] = (parallel_worker){ .run = &run, .stack = stacks };
#if defined(IR_THREADS)
    if (workers > 1 && mtx_init(&run.mutex, mtx_plain) == thrd_success)
        run.threaded = true;
    size_t started = 1;
    if (run.threaded) {
        for (; started < workers; ++started) {
            pool[started].run = &run;
            pool[started].stack = stacks + started * plan->depth;
            if (thrd_create(&pool[started].thread, execute_worker, &pool[started]) != thrd_success)
                break;
        }
    }
#endif
    execute_worker(&pool[0]);
#if defined(IR_THREADS)
    for (size_t i = 1; i < started; ++i)
        thrd_join(pool[i].thread, NULL);
    if (run.threaded)
        mtx_destroy(&run.mutex);
#endif
    status = IR_OK;

done:
    free(pool);
    free(stacks);
    return status;
}
