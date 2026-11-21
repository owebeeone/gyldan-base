// The parts of CRC-32C (BASE-31) that are the same on every host: the
// polynomial, its lookup tables, the software update, and the zero-run
// operators that join lanes computed side by side. crc32c.h and each
// platform's crc32c_hardware.h build on them. Not an interface.
//
// A "register" here is the raw CRC state: no initial value is applied on the
// way in and no final complement on the way out. The CRC-32C instructions of
// x86-64 (SSE4.2) and ARMv8 update the same register, so every path gives the
// same value.
#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "gyldan/base/bytes.h"

namespace gyldan::base::detail {

inline constexpr std::uint32_t crc32c_polynomial = 0x82f63b78; // reflected Castagnoli
inline constexpr std::uint32_t crc32c_initial = 0xffffffff;
inline constexpr std::uint32_t crc32c_final_xor = 0xffffffff;
inline constexpr std::size_t crc32c_table_size = 256;
inline constexpr unsigned crc32c_byte_bits = 8;
inline constexpr std::uint32_t crc32c_byte_mask = 0xff;
inline constexpr unsigned crc32c_register_bits = 32;
inline constexpr std::size_t crc32c_register_bytes = 4;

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

inline constexpr auto crc32c_slicing_tables = [] {
    std::array<std::array<std::uint32_t, crc32c_table_size>, 8> tables{};
    tables[0] = crc32c_table;
    for (std::size_t slice = 1; slice < tables.size(); ++slice) {
        for (std::size_t index = 0; index < crc32c_table_size; ++index) {
            const auto previous = tables[slice - 1][index];
            tables[slice][index] =
                crc32c_table[previous & crc32c_byte_mask] ^ (previous >> crc32c_byte_bits);
        }
    }
    return tables;
}();

// The register after `bytes`, starting from `state`, in software. Usable in
// constant evaluation.
constexpr std::uint32_t crc32c_software_update(std::uint32_t state, ByteView bytes) noexcept {
    std::size_t offset = 0;
    while (bytes.size() - offset >= 8) {
        // Explicit octet assembly avoids alignment, aliasing and host-endian
        // assumptions. Each table advances its byte through the remaining
        // zero-byte positions of this eight-byte block.
        const auto first = state ^ static_cast<std::uint32_t>(bytes[offset]) ^
                           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) ^
                           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) ^
                           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
        const auto &tables = crc32c_slicing_tables;
        state = tables[7][first & 0xffU] ^ tables[6][(first >> 8) & 0xffU] ^
                tables[5][(first >> 16) & 0xffU] ^ tables[4][first >> 24] ^
                tables[3][bytes[offset + 4]] ^ tables[2][bytes[offset + 5]] ^
                tables[1][bytes[offset + 6]] ^ tables[0][bytes[offset + 7]];
        offset += 8;
    }
    while (offset < bytes.size()) {
        state =
            crc32c_table[(state ^ bytes[offset]) & crc32c_byte_mask] ^ (state >> crc32c_byte_bits);
        ++offset;
    }
    return state;
}

// The instructions take eight bytes at a time, as one word whose lowest byte
// is the first.
inline constexpr std::size_t crc32c_word_bytes = 8;

inline std::uint64_t crc32c_word(const std::uint8_t *bytes) noexcept {
    std::uint64_t word = 0;
    std::memcpy(&word, bytes, sizeof word);
    if constexpr (std::endian::native == std::endian::big) {
        word = std::byteswap(word);
    }
    return word;
}

// Lanes. An instruction's result is needed by the next one on the same
// register, so a long run is split into three equal lanes updated together.
// The first lane continues from the register so far; the other two start
// from an empty register and are joined on afterwards.
inline constexpr std::size_t crc32c_lane_count = 3;
inline constexpr std::uint32_t crc32c_lane_start = 0;

struct Crc32cLanes {
    std::uint32_t first;
    std::uint32_t second;
    std::uint32_t third;
};

// A run of zero bytes as an operator on the register. Read as a polynomial,
// the register after a run of n zero bytes is the register before it times
// x^(8n), modulo the CRC polynomial. That is linear, so advancing over the
// run is four table lookups, one per byte of the register. Joining a lane
// onto the register before it is then
//   joined = run.advance(before) ^ lane
// where the run is as long as the lane.
class Crc32cZeroRun {
  public:
    // A run of `length` zero bytes.
    constexpr explicit Crc32cZeroRun(std::size_t length) noexcept : bytes_(length) {
        // x^(8 * length), by squaring and multiplying...
        std::uint32_t power = polynomial_one;
        std::uint32_t square = polynomial_x;
        for (std::size_t exponent = length * crc32c_byte_bits; exponent != 0; exponent >>= 1) {
            if ((exponent & 1U) != 0U) {
                power = product(power, square);
            }
            square = product(square, square);
        }
        // ...the image of each register bit: the top bit is x^0, and each
        // lower bit is the one above it times x...
        std::array<std::uint32_t, crc32c_register_bits> images{};
        images[crc32c_register_bits - 1] = power;
        for (std::size_t bit = crc32c_register_bits - 1; bit != 0; --bit) {
            images[bit - 1] = times_x(images[bit]);
        }
        // ...and the images of every value of each byte of the register.
        for (std::size_t position = 0; position < crc32c_register_bytes; ++position) {
            auto &table = tables_[position];
            for (std::size_t bit = 0; bit < crc32c_byte_bits; ++bit) {
                const std::size_t half = std::size_t{1} << bit;
                for (std::size_t value = 0; value < half; ++value) {
                    table[half + value] = table[value] ^ images[position * crc32c_byte_bits + bit];
                }
            }
        }
    }

    constexpr std::size_t bytes() const noexcept {
        return bytes_;
    }

    // The register after the run, from `state`.
    constexpr std::uint32_t advance(std::uint32_t state) const noexcept {
        return tables_[0][state & crc32c_byte_mask] ^
               tables_[1][(state >> crc32c_byte_bits) & crc32c_byte_mask] ^
               tables_[2][(state >> (2 * crc32c_byte_bits)) & crc32c_byte_mask] ^
               tables_[3][state >> (3 * crc32c_byte_bits)];
    }

  private:
    // The register as a polynomial: its top bit is the coefficient of x^0
    // and its bottom bit that of x^31, as the reflected update has it.
    static constexpr std::uint32_t polynomial_one = std::uint32_t{1} << (crc32c_register_bits - 1);
    static constexpr std::uint32_t polynomial_x = polynomial_one >> 1;

    // `value` times x, modulo the CRC polynomial: one zero bit.
    static constexpr std::uint32_t times_x(std::uint32_t value) noexcept {
        return (value & 1U) != 0U ? (value >> 1) ^ crc32c_polynomial : value >> 1;
    }

    // `left` times `right`, modulo the CRC polynomial.
    static constexpr std::uint32_t product(std::uint32_t left, std::uint32_t right) noexcept {
        std::uint32_t result = 0;
        for (std::uint32_t term = polynomial_one; term != 0; term >>= 1) {
            if ((left & term) != 0U) {
                result ^= right;
            }
            right = times_x(right);
        }
        return result;
    }

    std::size_t bytes_;
    std::array<std::array<std::uint32_t, crc32c_table_size>, crc32c_register_bytes> tables_{};
};

// The lane lengths, longest first. A long lane joins rarely; a short one
// lets a run of a few hundred bytes use lanes too. Each is whole words.
inline constexpr Crc32cZeroRun crc32c_long_lane{8192};
inline constexpr Crc32cZeroRun crc32c_short_lane{256};

static_assert(crc32c_long_lane.bytes() % crc32c_word_bytes == 0 &&
              crc32c_short_lane.bytes() % crc32c_word_bytes == 0);

} // namespace gyldan::base::detail
