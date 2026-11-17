// What gyldan requires of a host (BASE-46), and the one place that knows how
// a host's byte order relates to the big-endian order gyldan stores.
#pragma once

#include <bit>
#include <concepts>
#include <limits>

namespace gyldan::base::detail {

inline constexpr int required_byte_bits = 8;

// A host with eight-bit bytes and a byte order that is big-endian or
// little-endian. A parameter rather than the native facts, so the refusal can
// be tested.
constexpr bool is_supported_host(std::endian order, int byte_bits) noexcept {
    return byte_bits == required_byte_bits &&
           (order == std::endian::big || order == std::endian::little);
}

static_assert(is_supported_host(std::endian::native, std::numeric_limits<unsigned char>::digits),
              "gyldan needs eight-bit bytes and a big-endian or little-endian host (BASE-46)");

// The word whose bytes in memory, on a host of byte order `Order`, are the
// big-endian bytes of `value`. Its own inverse.
template <std::endian Order, std::unsigned_integral Word>
constexpr Word big_endian_word(Word value) noexcept {
    if constexpr (Order == std::endian::little) {
        return std::byteswap(value);
    } else {
        return value;
    }
}

} // namespace gyldan::base::detail
