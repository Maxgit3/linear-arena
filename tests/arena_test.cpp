#include <gtest/gtest.h>
#include <cstdint>
#include <list>
#include <numeric>
#include <vector>
#include "fast_ds/arena.hpp"
#include "fast_ds/arena_allocator.hpp"

TEST(LinearArenaTest, RespectsMemoryAlignment) {
    fast_ds::LinearArena arena(1024);

    // 1. Allocate 1 byte (leaves current_ at an unaligned odd address)
    void* p1 = arena.allocate(1, 1);
    EXPECT_EQ(arena.bytes_used(), 1);

    // 2. Allocate an 8-byte aligned double -> must skip 7 padding bytes
    double* d = arena.create<double>(3.14159);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(d) % alignof(double), 0);
    EXPECT_DOUBLE_EQ(*d, 3.14159);
    EXPECT_EQ(arena.bytes_used(), 16); // 1B + 7B pad + 8B double

    // 3. Allocate a 32-byte AVX-aligned block -> must align to 32-byte boundary
    void* avx_ptr = arena.allocate(64, 32);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(avx_ptr) % 32, 0);
    (void)p1;
}

TEST(LinearArenaTest, ThrowsBadAllocOnOverflow) {
    fast_ds::LinearArena arena(64);
    void* p = arena.allocate(48, 8);
    EXPECT_NE(p, nullptr);

    // Asking for 32 more bytes exceeds 64B capacity
    EXPECT_THROW((void)arena.allocate(32, 8), std::bad_alloc);
}

TEST(LinearArenaTest, BulkResetReclaimsMemory) {
    fast_ds::LinearArena arena(128);
    (void)arena.allocate(100, 8);
    EXPECT_GE(arena.bytes_used(), 100);

    arena.reset();
    EXPECT_EQ(arena.bytes_used(), 0);
    EXPECT_EQ(arena.bytes_remaining(), 128);

    // Can allocate full capacity again after reset
    void* p = arena.allocate(128, 8);
    EXPECT_NE(p, nullptr);
}

TEST(LinearArenaTest, VisualTraceDemo) {
    // 48-byte arena to clearly visualize used bytes (#) vs alignment padding (.)
    fast_ds::LinearArena<true> traced_arena(48);

    char* c = traced_arena.create<char>('A');         // 1B at offset 0
    int* i = traced_arena.create<int>(42);            // 3B padding + 4B int (offsets 4..7)
    double* d = traced_arena.create<double>(99.5);    // 8B double (offsets 8..15)
    void* simd = traced_arena.allocate(16, 32);       // 16B padding to reach 32B boundary + 16B data

    EXPECT_EQ(*c, 'A');
    EXPECT_EQ(*i, 42);
    EXPECT_DOUBLE_EQ(*d, 99.5);
    EXPECT_NE(simd, nullptr);

    traced_arena.reset();
}

TEST(LinearArenaTest, WorksWithStlContainers) {
    fast_ds::LinearArena arena(1024 * 64); // 64 KiB arena
    fast_ds::ArenaAllocator<int> alloc(arena);

    {
        std::list<int, fast_ds::ArenaAllocator<int>> arena_list(alloc);
        std::vector<int, fast_ds::ArenaAllocator<int>> arena_vec(alloc);

        for (int i = 1; i <= 100; ++i) {
            arena_list.push_back(i);
            arena_vec.push_back(i * 2);
        }

        int list_sum = std::accumulate(arena_list.begin(), arena_list.end(), 0);
        EXPECT_EQ(list_sum, 5050);
        EXPECT_EQ(arena_vec[99], 200);
        EXPECT_GT(arena.bytes_used(), 0);
    } // Containers go out of scope; individual deallocate() calls are fast no-ops

    // Reclaim all memory in O(1)
    arena.reset();
    EXPECT_EQ(arena.bytes_used(), 0);
}