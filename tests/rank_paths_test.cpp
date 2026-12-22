// The rank of quad_rank (src/rank2.h) in the version this compilation selects, against counting: every position
// and symbol of random sequences of 2-bit symbols, of sequences of one symbol (the largest sums of a block) and of
// long runs, for blocks of 64, 128 and 256 bytes; also rank_symbol, rank_pair_near and the symbols themselves.
// The Makefile (rank-paths-test) compiles it once per version that the machine runs and per size of a cache line
// (FMSI2_CACHE_LINE): the vector or word-wise versions are otherwise not tested where the tests are compiled
// without -march (x86-64 by default), nor is the reading of 256-byte blocks for lines of the other size.

#include "../src/rank2.h"

#include <cstdio>
#include <random>
#include <vector>

static int failures = 0;

static void expect(bool ok, const char *what, size_t bytes, int kind, size_t size, size_t i, int c) {
    if (ok) return;
    if (failures++ < 10) {
        std::printf("FAILED %s: blocks of %zu bytes, sequence %d of %zu symbols, position %zu, symbol %d\n", what, bytes,
                    kind, size, i, c);
    }
}

template <size_t BYTES>
static void test_blocks() {
    std::mt19937_64 rng(BYTES);
    const size_t block = fmsi2::quad_rank<BYTES>::BLOCK_SYMBOLS, super = block * fmsi2::quad_rank<BYTES>::SUPER_BLOCKS;
    for (int kind = 0; kind < 3; ++kind) {
        for (size_t size : {(size_t)0, (size_t)1, block - 1, block, block + 1, 9 * block + 5, super + 1, 2 * super + 77}) {
            std::vector<uint8_t> symbols(size);
            fmsi2::quad_rank<BYTES> ranks(size);
            uint8_t current = (uint8_t)(rng() % 4);
            for (size_t i = 0; i < size; ++i) {
                if (kind == 0) current = (uint8_t)(rng() % 4);
                if (kind == 2 && rng() % 300 == 0) current = (uint8_t)(rng() % 4);
                symbols[i] = current;
                ranks.set(i, current);
            }
            ranks.finalize();
            std::vector<size_t> counts(4, 0);
            for (size_t i = 0; i <= size; ++i) {
                for (int c = 0; c < 4; ++c) {
                    expect(ranks.rank(i, (uint8_t)c) == counts[c], "rank", BYTES, kind, size, i, c);
                    uint8_t symbol = 0;
                    expect(ranks.rank_symbol(i, (uint8_t)c, symbol) == counts[c], "rank_symbol", BYTES, kind, size, i, c);
                    if (i < size) expect(symbol == symbols[i], "symbol of rank_symbol", BYTES, kind, size, i, c);
                }
                for (size_t distance : {1, 2, 3, 17, 28, 29, 300}) {
                    if (i + distance > size) continue;
                    const uint8_t c = (uint8_t)(rng() % 4);
                    size_t rank_i = 0, rank_j = 0;
                    ranks.rank_pair_near(i, i + distance, c, rank_i, rank_j);
                    expect(rank_i == ranks.rank(i, c) && rank_j == ranks.rank(i + distance, c), "rank_pair_near", BYTES,
                           kind, size, i, c);
                }
                if (i < size) {
                    expect(ranks[i] == symbols[i], "symbol", BYTES, kind, size, i, symbols[i]);
                    counts[symbols[i]]++;
                }
            }
        }
    }
}

int main() {
    test_blocks<64>();
    test_blocks<128>();
    test_blocks<256>();
    std::printf("rank of blocks of 64, 128 and 256 bytes (%s): %s\n", fmsi2::rank_code_paths(),
                failures == 0 ? "ok" : "FAILED");
    return failures == 0 ? 0 : 1;
}
