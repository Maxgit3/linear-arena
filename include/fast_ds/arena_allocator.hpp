#pragma once

#include <cstddef>
#include <type_traits>
#include "fast_ds/arena.hpp"

namespace fast_ds {

// T is any type, EnableTrace is a boolean that enables visual tracing of memory usage in the arena
template <typename T, bool EnableTrace = false>
class ArenaAllocator {
public:
    // type aliases required by STL allocator interface
    using value_type = T;
    using arena_type = LinearArena<EnableTrace>;
    // Explicit rebind required because EnableTrace is a non-type bool template parameter
    template <typename U>
    struct rebind {
        using other = ArenaAllocator<U, EnableTrace>;
    };

    // Tell STL containers that copying/moving the container keeps the same arena reference
    using propagate_on_container_copy_assignment = std::false_type;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;

    // constructor defined as explicit to avoid accidental implicit conversions from arena_type to ArenaAllocator
    // stores a pointer to the arena, which is used for all allocations
    explicit ArenaAllocator(arena_type& arena) noexcept : arena_(&arena) {}

    // Converting constructor required so std::list<int> can rebind to ArenaAllocator<ListNode<int>>
    // std::list<int> will call this constructor when it needs to allocate ListNode<int> instead of int
    template <typename U>
    ArenaAllocator(const ArenaAllocator<U, EnableTrace>& other) noexcept
        : arena_(other.arena_) {}
    // Allocates memory for n objects of type T from the arena, ensuring proper alignment
    [[nodiscard]] T* allocate(std::size_t n) {
        return static_cast<T*>(arena_->allocate(n * sizeof(T), alignof(T)));
    }

    void deallocate(T* /*ptr*/, std::size_t /*n*/) noexcept {
        // Intentional no-op: memory is reclaimed in bulk via arena.reset()
    }

    // Equality comparison operators for allocator instances
    template <typename U, bool OtherTrace>
    bool operator==(const ArenaAllocator<U, OtherTrace>& other) const noexcept {
        return arena_ == other.arena_;
    }

private:
    // Allow ArenaAllocator<U, OtherTrace> to access private members of ArenaAllocator<T, EnableTrace>
    template <typename U, bool OtherTrace>
    friend class ArenaAllocator;

    // Pointer to the arena from which memory is allocated
    arena_type* arena_;
};

} // namespace fast_ds
