#pragma once
#include <cstdint>

namespace gyldan::base {
// Per-handle settings for the persisted tree layout.
struct TreeLayout {
    std::uint64_t bplus_node_size = 8;
    std::uint64_t radix_node_size = 64;

    static constexpr bool supports(std::uint64_t size) noexcept {
        return size == 8 || size == 64;
    }

    constexpr bool valid() const noexcept {
        return supports(bplus_node_size) && supports(radix_node_size);
    }

    friend constexpr bool operator==(const TreeLayout &, const TreeLayout &) = default;
};
} // namespace gyldan::base
