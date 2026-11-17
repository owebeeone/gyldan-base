// CRC-32C over a view of bytes, in one call or incrementally (BASE-31).
//
// The Castagnoli polynomial, reflected, with an all-ones initial state and a
// final complement, as RFC 3720 specifies. A Checksum32 is written into
// stored bytes like any other number: big-endian, through the byte codec.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "gyldan/base/bytes.h"
#include "gyldan/base/number.h"

namespace gyldan::base {

class Crc32c;

// A 32-bit checksum. A typed number: it compares, and nothing else.
class Checksum32 : public TypedNumber<Checksum32, std::uint32_t> {
  private:
    friend struct NumberAccess;
    friend class Crc32c;

    constexpr explicit Checksum32(std::uint32_t value) noexcept : TypedNumber(value) {}

    static constexpr Checksum32 from_representation(std::uint32_t value) noexcept {
        return Checksum32(value);
    }
};

namespace detail {

inline constexpr std::uint32_t crc32c_polynomial = 0x82f63b78; // reflected Castagnoli
inline constexpr std::uint32_t crc32c_initial = 0xffffffff;
inline constexpr std::uint32_t crc32c_final_xor = 0xffffffff;
inline constexpr std::size_t crc32c_table_size = 256;
inline constexpr unsigned crc32c_byte_bits = 8;
inline constexpr std::uint32_t crc32c_byte_mask = 0xff;

inline constexpr std::array<std::uint32_t, crc32c_table_size> crc32c_table = [] {
    std::array<std::uint32_t, crc32c_table_size> table{};
    for (std::size_t index = 0; index < table.size(); ++index) {
        auto value = static_cast<std::uint32_t>(index);
        for (unsigned bit = 0; bit < crc32c_byte_bits; ++bit) {
            value = (value & 1U) != 0U ? (value >> 1) ^ crc32c_polynomial : value >> 1;
        }
        table[index] = value;
    }
    return table;
}();

} // namespace detail

class Crc32c {
  public:
    static constexpr Checksum32 of(ByteView bytes) noexcept {
        Crc32c crc;
        crc.add(bytes);
        return crc.value();
    }

    constexpr void add(ByteView bytes) noexcept {
        for (const std::uint8_t byte : bytes) {
            state_ = detail::crc32c_table[(state_ ^ byte) & detail::crc32c_byte_mask] ^
                     (state_ >> detail::crc32c_byte_bits);
        }
    }

    // The checksum of everything added so far. Adding more afterwards
    // continues from where it was.
    constexpr Checksum32 value() const noexcept {
        return Checksum32(state_ ^ detail::crc32c_final_xor);
    }

  private:
    std::uint32_t state_ = detail::crc32c_initial;
};

} // namespace gyldan::base
