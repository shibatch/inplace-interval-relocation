"""Generate the ten large interval lists, in integer transfer units."""
import random


def block_records(lengths, order, src_gaps=None, dst_gaps=None):
    # order[j] is the original block placed at destination position j.
    R = len(lengths)
    src_gaps = [0] * R if src_gaps is None else src_gaps
    dst_gaps = [0] * R if dst_gaps is None else dst_gaps
    S, D = [], [0] * R
    x = 0
    for i, n in enumerate(lengths):
        x += src_gaps[i]
        S.append(x)
        x += n
    x = 0
    for j, i in enumerate(order):
        x += dst_gaps[j]
        D[i] = x
        x += lengths[i]
    return [(S[i], D[i], lengths[i]) for i in range(R)]


def generate_cases():
    m = 2**24
    yield "Equal swap", block_records([m, m], [1, 0])
    yield "Skew swap", block_records([m, 1], [1, 0])
    yield "Near-equal swap", block_records([m+1, m], [1, 0])
    f, g = 1, 1
    for _ in range(34):
        f, g = g, f+g
    yield "Fibonacci swap", block_records([f, g], [1, 0])
    yield "Three blocks", block_records(
        [m+7, m//2+13, m//3+5], [2, 0, 1])
    rng = random.Random(20261224)
    for R in (16, 64, 256, 1024):
        lengths = [rng.randint(2**15, 2**20) for _ in range(R)]
        order = list(range(R))
        rng.shuffle(order)
        yield f"Random {R}", block_records(lengths, order)
    R = 64
    lengths = [rng.randint(2**15, 2**20) for _ in range(R)]
    order = list(range(R))
    rng.shuffle(order)
    yield "Gaps 64", block_records(
        lengths, order,
        src_gaps=[rng.randrange(2**14) for _ in range(R)],
        dst_gaps=[rng.randrange(2**14) for _ in range(R)])
