#include "relocate.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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
    enum node_kind kind;
    size_t edges, depth;
    size_t real_prefix, real_suffix, longest_real;
    bool has_virtual;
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

struct ir_plan {
    size_t buffer_size;
    ir_move direct;
    rotation rotate;
    ir_move *wave_copies;
    size_t wave_copy_count, wave_count;
    node *nodes;
    size_t node_count, node_capacity, depth;
    group *groups;
    size_t group_count;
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
        if (root->has_virtual) {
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
    size_t longest = longest_open_path(plan);
    if (!longest || longest > reverse_wave_limit(count, plan->node_count + plan->group_count))
        return;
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
                if (waves == longest)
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

    if (waves != longest)
        goto done;
    size_t volume = 0;
    for (size_t i = 0; i < count; ++i)
        volume += destinations[i].end - destinations[i].start;
    if (covered == volume) {
        free(plan->nodes);
        free(plan->groups);
        plan->nodes = NULL;
        plan->groups = NULL;
        plan->node_count = plan->node_capacity = plan->depth = plan->group_count = 0;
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
    /* Section 6.3's run summary. Slice offsets preserve real/virtual flags. */
    if (!value.has_virtual) {
        value.real_prefix = value.real_suffix = value.longest_real = value.edges;
    } else if (value.kind == CONCAT) {
        const node *first = &plan->nodes[value.as.concat.first];
        const node *second = &plan->nodes[value.as.concat.second];
        value.real_prefix = first->real_prefix;
        if (!first->has_virtual)
            value.real_prefix += second->real_prefix;
        value.real_suffix = second->real_suffix;
        if (!second->has_virtual)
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
        .has_virtual = a->has_virtual || b->has_virtual, .as.concat = { first, second }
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
            .has_virtual = parent->has_virtual,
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

static bool contract_phase(ir_plan *plan, label *labels, size_t tails[2], enum row row)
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
        size_t end = width;
        for (size_t i = tails[other]; i != winner; i = labels[i].links[other].prev) {
            end -= labels[i].width;
            size_t start = row == SOURCE ? end : end - (passes - 1) * pass_width;
            if (!extend_path(plan, &labels[i], &labels[winner], row, start, pass_width, passes))
                return false;
        }
        labels[winner].width -= passes * pass_width;
    }

    /* At most one partial pass remains in this phase. */
    while (labels[winner].width > labels[tails[other]].width) {
        size_t loser = tails[other];
        labels[winner].width -= labels[loser].width;
        if (!extend_path(plan, &labels[loser], &labels[winner], row, labels[winner].width, 0, 1))
            return false;
        remove_label(labels, other, &tails[other], loser);
        insert_after(labels, other, &tails[other], winner, loser);
    }
    return true;
}

static ir_status reduce(ir_plan *plan, label *labels, size_t count)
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
    for (size_t i = 0; i < count; ++i) {
        labels[i].path = add_node(plan, (node){
            .kind = LEAF, .edges = 1, .depth = 1,
            .has_virtual = labels[i].virtual_edge, .as.leaf = labels[i].move
        });
        if (labels[i].path == NONE)
            return IR_NOMEM;
    }

    /* Both rows cover the same active prefix. Physical addresses live in leaves. */
    while (tails[SOURCE] != NONE) {
        size_t a = tails[SOURCE], b = tails[DESTINATION];
        if (a == b) {
            plan->groups[plan->group_count++] = (group){ labels[a].width, labels[a].path };
            remove_label(labels, SOURCE, &tails[SOURCE], a);
            remove_label(labels, DESTINATION, &tails[DESTINATION], a);
        } else if (labels[a].width == labels[b].width) {
            labels[b].path = concat(plan, labels[b].path, labels[a].path);
            if (labels[b].path == NONE)
                return IR_NOMEM;
            remove_label(labels, SOURCE, &tails[SOURCE], a);
            remove_label(labels, DESTINATION, &tails[DESTINATION], b);
            insert_after(labels, DESTINATION, &tails[DESTINATION], a, b);
            remove_label(labels, DESTINATION, &tails[DESTINATION], a);
        } else {
            enum row winner = labels[a].width > labels[b].width ? SOURCE : DESTINATION;
            if (!contract_phase(plan, labels, tails, winner))
                return IR_NOMEM;
        }
    }
    return IR_OK;
}

static ir_status build_plan(ir_plan *plan, const ir_move *moves, size_t count)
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
    if (count == 1) {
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
    if (real <= 1) {
        if (real == 1)
            plan->direct = moves[src[0].label];
        goto done;
    }
    if (IR_ROTATION_FAST_PATH && real == 2 &&
        find_rotation(moves[src[0].label], moves[src[1].label], &plan->rotate))
        goto done;

    size_t ns = difference(src, dst, real, src_only);
    size_t nd = difference(dst, src, real, dst_only);
    /* Each virtual label consumes at least one of the two remaining pieces. */
    labels = array_alloc(real + ns + nd, sizeof(*labels));
    if (!labels) {
        status = IR_NOMEM;
        goto done;
    }
    size_t used = 0;
    for (size_t i = 0; i < real; ++i)
        labels[used++] = make_label(moves[src[i].label], false);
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
    status = reduce(plan, labels, used);
    free(labels);
    if (status == IR_OK)
        plan_reverse_waves(plan, moves, dst, real, dst_only, nd);

done:
    free(ranges);
    return status;
}

ir_status ir_plan_build(ir_plan **out, size_t buffer_size, const ir_move *moves, size_t count)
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

    ir_status status = count ? build_plan(plan, moves, count) : IR_OK;
    if (status != IR_OK) {
        ir_plan_destroy(plan);
        return status;
    }
    *out = plan;
    return IR_OK;
}

void ir_plan_destroy(ir_plan *plan)
{
    if (plan) {
        free(plan->wave_copies);
        free(plan->nodes);
        free(plan->groups);
        free(plan);
    }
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

/* Visit edge ranks [lo, hi) in reverse. Each stack entry is a pending subtree
 * or the remaining prefix of a repetition. Storage depends on DAG depth. */
typedef struct {
    size_t node, offset, lo, hi;
} frame;

static size_t repeat_offset(const node *n, size_t repetition)
{
    size_t distance = repetition * n->as.repeat.stride;
    return n->as.repeat.descending ? n->as.repeat.start - distance
                                  : n->as.repeat.start + distance;
}

static void copy_leaf(unsigned char *buffer, const node *leaf, size_t offset, size_t width)
{
    ir_move move = leaf->as.leaf;
    memmove(buffer + move.dst + offset, buffer + move.src + offset, width);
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
            if (!n->has_virtual)
                copy_leaf(buffer, n, f.offset, width);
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
            if (part->kind == LEAF && n->as.repeat.stride == width) {
                /* Consecutive slices of one translation can share a memmove. */
                if (!part->has_virtual) {
                    size_t index = n->as.repeat.descending ? f.hi - 1 : f.lo;
                    copy_leaf(buffer, part, f.offset + repeat_offset(n, index), (f.hi - f.lo) * width);
                }
                continue;
            }
            size_t index = (f.hi - 1) / part->edges;
            size_t base = index * part->edges;
            if (f.lo < base)
                stack[used++] = (frame){ f.node, f.offset, f.lo, base };
            stack[used++] = (frame){ child, f.offset + repeat_offset(n, index),
                                    f.lo > base ? f.lo - base : 0, f.hi - base };
        }
    }
}

static size_t first_virtual(const ir_plan *plan, size_t id)
{
    size_t rank = 0;
    for (;;) {
        const node *n = &plan->nodes[id];
        if (n->kind == LEAF)
            return rank;
        if (n->kind == REPEAT) {
            id = n->as.repeat.child;
        } else {
            size_t first = n->as.concat.first;
            if (plan->nodes[first].has_virtual) {
                id = first;
            } else {
                rank += plan->nodes[first].edges;
                id = n->as.concat.second;
            }
        }
    }
}

static ir_move first_edge(const ir_plan *plan, size_t id)
{
    size_t offset = 0;
    for (;;) {
        const node *n = &plan->nodes[id];
        if (n->kind == LEAF) {
            ir_move move = n->as.leaf;
            return (ir_move){ move.src + offset, move.dst + offset, 0 };
        }
        if (n->kind == CONCAT) {
            id = n->as.concat.first;
        } else {
            offset += n->as.repeat.start;
            id = n->as.repeat.child;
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

static void execute_closed(const ir_plan *plan, unsigned char *buffer, frame *stack, group g)
{
    ir_move first = first_edge(plan, g.path);
    size_t edges = plan->nodes[g.path].edges;
    if (edges == 2) {
        /* The two ranges belong to disjoint positions in a group of swaps. */
        swap_cycle_pair(buffer + first.src, buffer + first.dst, g.width);
        return;
    }
    for (size_t offset = 0; offset < g.width;) {
        size_t saved;
        size_t width = min_size(g.width - offset, sizeof(saved));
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
    for (size_t i = 0; i < plan->wave_copy_count; ++i) {
        ir_move move = plan->wave_copies[i];
        memmove(bytes + move.dst, bytes + move.src, move.length);
    }
    for (size_t i = 0; i < plan->group_count; ++i) {
        group g = plan->groups[i];
        const node *root = &plan->nodes[g.path];
        if (root->has_virtual) {
            if (plan->wave_copy_count)
                continue;
            /* Cut the cycle at a virtual edge, then copy toward each path start. */
            size_t cut = first_virtual(plan, g.path);
            copy_reverse(plan, bytes, stack, (frame){ g.path, 0, 0, cut }, g.width);
            copy_reverse(plan, bytes, stack, (frame){ g.path, 0, cut + 1, root->edges }, g.width);
        } else {
            execute_closed(plan, bytes, stack, g);
        }
    }
    free(stack);
    return IR_OK;
}
