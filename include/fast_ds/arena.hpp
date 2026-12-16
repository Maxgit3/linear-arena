#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <new>
#include <string>
#include <utility>
#include <vector>

// Enable manual ASan poisoning in Debug builds when AddressSanitizer is active
// This allows the arena to poison unused memory and unpoison allocated slices, helping catch
// use-after-free and out-of-bounds errors in client code.
#if defined(__has_feature)
#  if __has_feature(address_sanitizer)
#    define FAST_DS_HAS_ASAN 1
#  endif
#elif defined(__SANITIZE_ADDRESS__)
#  define FAST_DS_HAS_ASAN 1
#endif

#ifdef FAST_DS_HAS_ASAN
#  include <sanitizer/asan_interface.h>
#  define ASAN_POISON(addr, size)   ASAN_POISON_MEMORY_REGION((addr), (size))
#  define ASAN_UNPOISON(addr, size) ASAN_UNPOISON_MEMORY_REGION((addr), (size))
#else
#  define ASAN_POISON(addr, size)   ((void)0)
#  define ASAN_UNPOISON(addr, size) ((void)0)
#endif

// namespace to avoid collisions with other libraries that may define an Arena class
namespace fast_ds {

// compile-time option to enable tracing of allocations and memory map visualization
template <bool EnableTrace = false>


class LinearArena {
public:
    explicit LinearArena(std::size_t capacity_bytes)
        : capacity_(capacity_bytes) { // initialize capacity_ before using it in the assert
        assert(capacity_bytes > 0 && "Arena capacity must be greater than 0");

        // Allocate a single contiguous block aligned to max_align_t required by the most strict type of data
        // cast to std::byte* pointer
        buffer_ = static_cast<std::byte*>(
            ::operator new(capacity_, std::align_val_t{alignof(std::max_align_t)})
        );
        // Initialize current_ and end_ pointers to manage the bump allocation for Arena
        current_ = buffer_;
        end_ = buffer_ + capacity_;

        // removes tracing if EnableTrace is false, avoiding unnecessary heap allocations and runtime overhead
        if constexpr (EnableTrace) {
            trace_map_.assign(capacity_, '_');
            std::cout << "[ARENA_INIT] Allocated " << capacity_ << " bytes at "
                      << static_cast<void*>(buffer_) << "\n";
            print_memory_map();
        }

        // Poison the entire buffer until slices are explicitly allocated
        ASAN_POISON(buffer_, capacity_);
    }

    // Destructor: Unpoison the entire buffer and free the allocated memory
    // remove alignment and deallocate the buffer using operator delete with alignment
    ~LinearArena() {
        ASAN_UNPOISON(buffer_, capacity_);
        ::operator delete(buffer_, std::align_val_t{alignof(std::max_align_t)});
        if constexpr (EnableTrace) {
            std::cout << "[ARENA_DESTROY] Freed " << capacity_ << " byte arena block\n";
        }
    }

    // Non-copyable and non-movable (internal pointers into the arena must remain stable)
    // delete copy and move constructors and assignment operators to prevent copying or moving the arena
    LinearArena(const LinearArena&) = delete;
    LinearArena& operator=(const LinearArena&) = delete;
    LinearArena(LinearArena&&) = delete;
    LinearArena& operator=(LinearArena&&) = delete;

    // --- Core Bump Allocation ---
    [[nodiscard]] void* allocate(std::size_t size_bytes,
                                 std::size_t alignment = alignof(std::max_align_t)) {
        // Alignment must be a power of two
        assert((alignment & (alignment - 1)) == 0 && "Alignment must be a power of two");

        // convert current_ pointer to uintptr_t for alignment calculations (integer arithmetic)
        std::uintptr_t raw_addr = reinterpret_cast<std::uintptr_t>(current_);
        // Align the address to the requested alignment using bitwise operations
        std::uintptr_t aligned_addr = (raw_addr + (alignment - 1)) & ~(alignment - 1);
        // convert aligned address back to std::byte* pointer for allocation
        std::byte* aligned_ptr = reinterpret_cast<std::byte*>(aligned_addr);

        // Check if aligned allocation fits in remaining capacity
        if (aligned_ptr + size_bytes > end_) {
            throw std::bad_alloc();
        }

        if constexpr (EnableTrace) {
            // print padding between current_ pointer and buffer and data pointer and buffer
            std::size_t pad_start = static_cast<std::size_t>(current_ - buffer_);
            std::size_t data_start = static_cast<std::size_t>(aligned_ptr - buffer_);
            for (std::size_t i = pad_start; i < data_start; ++i) {
                trace_map_[i] = '.'; // Alignment padding byte
            }
            for (std::size_t i = data_start; i < data_start + size_bytes; ++i) {
                trace_map_[i] = '#'; // Active allocated byte
            }
        }

        // Unpoison the exact slice handed to the caller
        ASAN_UNPOISON(aligned_ptr, size_bytes);

        // advance the current_ pointer to the end of the allocated slice for the next allocation
        current_ = aligned_ptr + size_bytes;

        if constexpr (EnableTrace) {
            // print allocation details including size, alignment, padding, and pointer address
            std::size_t padding = static_cast<std::size_t>(aligned_ptr - (buffer_ + (raw_addr - reinterpret_cast<std::uintptr_t>(buffer_))));
            std::cout << "[ALLOC] " << size_bytes << "B (align=" << alignment
                      << ", pad=" << padding << "B) -> " << static_cast<void*>(aligned_ptr) << "\n";
            print_memory_map();
        }

        return aligned_ptr;
    }
    // 1. Current position
    //     ↓
    // 2. Align it properly
    //     ↓
    // 3. Verify enough space remains
    //     ↓
    // 4. Mark memory as allocated
    //     ↓
    // 5. Unpoison for ASan
    //     ↓
    // 6. Move current_ forward
    //     ↓
    // 7. Return pointer

    // Helper: Allocate raw aligned space and construct T in place
    // T can be any type, and Args are the constructor arguments for T. This method combines allocation and construction in one step.
    template <typename T, typename... Args>
    [[nodiscard]] T* create(Args&&... args) {
        void* mem = allocate(sizeof(T), alignof(T));
        return new (mem) T(std::forward<Args>(args)...);
    }

    // O(1) Bulk Reset: Reclaims entire arena in 1 CPU instruction
    // resets the current_ pointer to the start of the buffer, effectively marking all memory as free. This is a fast operation but does not call destructors for any objects that may have been allocated in the arena.
    void reset() noexcept {
        current_ = buffer_;
        ASAN_POISON(buffer_, capacity_);

        if constexpr (EnableTrace) {
            std::fill(trace_map_.begin(), trace_map_.end(), '_');
            std::cout << "[RESET] Reclaimed all " << capacity_ << " bytes in O(1)\n";
            print_memory_map();
        }
    }

    // --- Metrics ---
    [[nodiscard]] std::size_t bytes_used() const noexcept {
        return static_cast<std::size_t>(current_ - buffer_);
    }

    [[nodiscard]] std::size_t bytes_remaining() const noexcept {
        return static_cast<std::size_t>(end_ - current_);
    }

    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

private:
    void print_memory_map() const {
        if constexpr (EnableTrace) {
            std::cout << "  Map (#=used, .=pad, _=free): [";
            std::size_t display_limit = capacity_ > 64 ? 64 : capacity_;
            for (std::size_t i = 0; i < display_limit; ++i) {
                std::cout << trace_map_[i];
            }
            if (capacity_ > 64) std::cout << "...";
            std::cout << "] (" << bytes_used() << "/" << capacity_ << "B)\n\n";
        }
    }

    std::byte* buffer_ = nullptr;
    std::byte* current_ = nullptr;
    std::byte* end_ = nullptr;
    std::size_t capacity_ = 0;
    std::vector<char> trace_map_; // Empty (0 heap allocs) when EnableTrace == false
};

} // namespace fast_ds
