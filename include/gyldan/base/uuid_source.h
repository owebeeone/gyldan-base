// What a source of new UUIDs provides (BASE-22), and the counting source for
// tests (BASE-23).
//
// The production source takes each UUID from the operating system's entropy
// and is supplied by gyldan-files (BASE-24); nothing here calls the system.
#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "gyldan/base/error.h"
#include "gyldan/base/uuid.h"

namespace gyldan::base {

// Every user of new UUIDs takes the source as a parameter.
template <class Source>
concept UuidSource = requires(Source &source) {
    { source.next() } -> std::same_as<Uuid>;
};

namespace detail {

// The fixed bits of a version 4 UUID of the RFC 9562 variant: the version in
// the high nibble of byte 6, and the variant in the top two bits of byte 8.
inline constexpr std::size_t version_byte = 6;
inline constexpr std::uint8_t version_mask = 0xf0;
inline constexpr std::uint8_t version_four = 0x40;
inline constexpr std::size_t variant_byte = 8;
inline constexpr std::uint8_t variant_mask = 0xc0;
inline constexpr std::uint8_t variant_rfc9562 = 0x80;

inline constexpr unsigned bits_per_byte = 8;
inline constexpr unsigned payload_bits = 122;
inline constexpr unsigned low_word_bits = std::numeric_limits<std::uint64_t>::digits;
inline constexpr std::uint64_t high_word_largest =
    (std::uint64_t{1} << (payload_bits - low_word_bits)) - 1;

// The bit of byte `index` at `bit` (7 the most significant) is fixed by the
// version or the variant.
constexpr bool is_fixed_bit(std::size_t index, unsigned bit) noexcept {
    const auto mask = static_cast<std::uint8_t>(1U << bit);
    return (index == version_byte && (version_mask & mask) != 0) ||
           (index == variant_byte && (variant_mask & mask) != 0);
}

} // namespace detail

// UUIDs in a fixed, repeatable order, for tests (BASE-23). Each has the form
// of version 4. The 122 bits that are not fixed count upwards through the
// bytes in order of significance, so the UUIDs ascend, none is nil, none is
// given twice, and two new sources give the same sequence. After the last of
// the 2^122, next() throws InvalidArgument, result_does_not_fit; it never
// wraps. Not for production, and not safe to share between writing threads.
class CountingUuidSource {
  public:
    CountingUuidSource() noexcept = default;

    // A source whose first UUID is the one after `last` in the sequence. The
    // version and variant bits of `last` are ignored.
    static CountingUuidSource continuing_after(const Uuid &last) noexcept {
        CountingUuidSource source;
        source.next_ = payload_of(last);
        source.advance();
        return source;
    }

    Uuid next() {
        if (exhausted_) {
            throw InvalidArgument(ArgumentFault::result_does_not_fit);
        }
        const Uuid uuid = compose(next_);
        advance();
        return uuid;
    }

  private:
    // A 122-bit count: `high` holds its top 58 bits.
    struct Payload {
        std::uint64_t high = 0;
        std::uint64_t low = 0;
    };

    void advance() noexcept {
        if (next_.low != std::numeric_limits<std::uint64_t>::max()) {
            ++next_.low;
            return;
        }
        next_.low = 0;
        if (next_.high == detail::high_word_largest) {
            exhausted_ = true;
            return;
        }
        ++next_.high;
    }

    // Visits every bit position that is not fixed, most significant first,
    // with the payload bit that goes there.
    template <class Visit> static void each_payload_bit(Visit &&visit) {
        unsigned payload_bit = detail::payload_bits;
        for (std::size_t index = 0; index < detail::uuid_bytes; ++index) {
            for (unsigned bit = detail::bits_per_byte; bit > 0; --bit) {
                if (detail::is_fixed_bit(index, bit - 1)) {
                    continue;
                }
                --payload_bit;
                visit(index, bit - 1, payload_bit);
            }
        }
    }

    static Uuid compose(const Payload &payload) noexcept {
        Uuid::Bytes bytes{};
        bytes[detail::version_byte] = detail::version_four;
        bytes[detail::variant_byte] = detail::variant_rfc9562;
        each_payload_bit([&](std::size_t index, unsigned bit, unsigned payload_bit) {
            const std::uint64_t word =
                payload_bit >= detail::low_word_bits ? payload.high : payload.low;
            const unsigned shift = payload_bit % detail::low_word_bits;
            if (((word >> shift) & 1U) != 0) {
                bytes[index] = static_cast<std::uint8_t>(bytes[index] | (1U << bit));
            }
        });
        return Uuid::from_bytes(bytes);
    }

    static Payload payload_of(const Uuid &uuid) noexcept {
        Payload payload;
        each_payload_bit([&](std::size_t index, unsigned bit, unsigned payload_bit) {
            if (((static_cast<unsigned>(uuid.bytes()[index]) >> bit) & 1U) == 0U) {
                return;
            }
            std::uint64_t &word = payload_bit >= detail::low_word_bits ? payload.high : payload.low;
            word |= std::uint64_t{1} << (payload_bit % detail::low_word_bits);
        });
        return payload;
    }

    Payload next_{};
    bool exhausted_ = false;
};

static_assert(UuidSource<CountingUuidSource>);

} // namespace gyldan::base
