#include <benchmark/benchmark.h>
#include <list>
#include <numeric>
#include <vector>
#include "fast_ds/arena.hpp"
#include "fast_ds/arena_allocator.hpp"

// --- 1. Raw Allocation & Deallocation (Heap vs. LinearArena) ---
static void BM_SystemHeap_AllocFree(benchmark::State& state) {
    // number of elements
    // count is the number of allocations you will perform during that benchmark run
    const int count = static_cast<int>(state.range(0));
    // array of pointers to the allocated memory blocks
    //not allocating the 64-byte blocks. It only allocates space for the pointers themselves.
    std::vector<void*> ptrs(count);

    // Google Repeats the benchmark enough times to get reliable timing
    for (auto _ : state) {
        for (int i = 0; i < count; ++i) {
            // add memory address to each ptrs[i] in the vector, allocating 64 bytes for each allocation
            // ::operator new allocates raw memory from the system heap, similar to malloc
            // :: syntax starts looking from the global namespace.
            ptrs[i] = ::operator new(64);
        }
        // Prevent compiler optimizations that might remove the the pointers
        benchmark::DoNotOptimize(ptrs.data());
        for (int i = 0; i < count; ++i) {
            // free the memory allocated for each ptrs[i] in the vector
            ::operator delete(ptrs[i]);
        }
    }
}
// run benchmark from 1024 to 65536 allocations, multiplying by 4 each time
BENCHMARK(BM_SystemHeap_AllocFree)->RangeMultiplier(4)->Range(1024, 1 << 16);

static void BM_LinearArena_AllocReset(benchmark::State& state) {
    const int count = static_cast<int>(state.range(0));
    //castting count to std::size_t and multiplying by 64 to get the total size of the arena in bytes, adding 1024 bytes for padding. 
    fast_ds::LinearArena arena(static_cast<std::size_t>(count) * 64 + 1024);

    for (auto _ : state) {
        for (int i = 0; i < count; ++i) {
            void* p = arena.allocate(64, 8);
            benchmark::DoNotOptimize(p);
        }
        arena.reset();
    }
}

//benchmarks is essentially comparing: General-purpose allocator vs Move a pointer* forward
BENCHMARK(BM_LinearArena_AllocReset)->RangeMultiplier(4)->Range(1024, 1 << 16);

// --- 2. Cache Locality: std::list<int> Construction + Traversal ---
static void BM_StdList_SystemHeap_BuildAndTraverse(benchmark::State& state) {
    const int count = static_cast<int>(state.range(0));

    // ✅ The benchmark builds a list with count elements.

    // ✅ Each element usually requires a heap allocation.

    // ✅ It then walks through every node and sums the values.

    //✅ Finally the list is destroyed and all nodes are freed before the next iteration.
    for (auto _ : state) {
        std::list<int> lst;
        for (int i = 0; i < count; ++i) {
            lst.push_back(i);
        }

        long long sum = 0;
        for (int val : lst) {
            sum += val;
        }
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(BM_StdList_SystemHeap_BuildAndTraverse)->RangeMultiplier(4)->Range(1024, 1 << 16);

static void BM_StdList_ArenaBacked_BuildAndTraverse(benchmark::State& state) {
    const int count = static_cast<int>(state.range(0));
    // Each std::list<int> node is ~24 bytes on 64-bit Linux; allocate 64B per node for headroom
    fast_ds::LinearArena arena(static_cast<std::size_t>(count) * 64);

    for (auto _ : state) {
        fast_ds::ArenaAllocator<int> alloc(arena);
        {
            std::list<int, fast_ds::ArenaAllocator<int>> lst(alloc);
            for (int i = 0; i < count; ++i) {
                lst.push_back(i);
            }

            long long sum = 0;
            for (int val : lst) {
                sum += val;
            }
            benchmark::DoNotOptimize(sum);
        }
        arena.reset();
    }
}
BENCHMARK(BM_StdList_ArenaBacked_BuildAndTraverse)->RangeMultiplier(4)->Range(1024, 1 << 16);
