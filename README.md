# LinearArena (`fast_ds::LinearArena` & `ArenaAllocator`)

A high-performance C++20 bump allocator and STL-compatible allocator adapter designed to eliminate heap fragmentation, lock contention, and pointer-chasing cache misses.

## Key Engineering Highlights
* **O(1) Bump Allocation & Bulk Reset:** Allocates from a single contiguous buffer using power-of-two bitwise alignment math (`(addr + (align - 1)) & ~(align - 1)`), reducing allocation cost to ~0.82 ns (~3 CPU cycles) and freeing entire arenas in a single pointer reset.
* **STL Container Compatibility (`ArenaAllocator<T>`):** Implements full C++20 allocator traits and `rebind` support so standard node-based containers (`std::list`, `std::map`) pack nodes contiguously in CPU cache.
* **Manual AddressSanitizer Poisoning:** Uses `<sanitizer/asan_interface.h>` (`ASAN_POISON_MEMORY_REGION`) in Debug builds to poison unallocated arena slices and immediately catch out-of-bounds reads/writes.
* **Zero-Overhead ASCII Byte Visualizer:** Pass `EnableTrace = true` (`LinearArena<true>`) to inspect active bytes (`#`), alignment padding (`.`), and free space (`_`) in real time, compiled out completely via `if constexpr` in Release builds.

## Benchmark Results (System Heap vs. `LinearArena`)
Measured on 8× 3.59 GHz CPU (L1d: 32 KiB, L2: 256 KiB, L3: 8 MiB) compiled with `-O3 -march=native`:

| Benchmark | Operations ($N$) | System Heap | `LinearArena` | Speedup |
| :--- | :---: | :---: | :---: | :---: |
| **64B Alloc + Free/Reset** | 1,024 | 35,570 ns | **800 ns** | **44.5× faster** |
| **64B Alloc + Free/Reset** | 4,096 | 204,828 ns | **3,350 ns** | **61.1× faster** |
| **64B Alloc + Free/Reset** | 16,384 | 1,031,833 ns | **13,113 ns** | **78.7× faster** |
| **64B Alloc + Free/Reset** | 65,536 | 3,915,439 ns | **53,677 ns** | **72.9× faster** |
| **`std::list<int>` Build & Sum** | 1,024 | 31,444 ns | **7,122 ns** | **4.4× faster** |
| **`std::list<int>` Build & Sum** | 65,536 | 2,726,031 ns | **508,206 ns** | **5.4× faster** |

## Build & Run

```bash
# Run Unit Tests with AddressSanitizer & UBSan
cmake -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure

# Run Release Benchmarks
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
./build-release/run_benchmarks
```
