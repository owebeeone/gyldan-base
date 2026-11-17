// The typed numbers more than one repository needs (BASE-13): a count of
// bytes, a byte alignment and a byte offset.
//
// Each is a template over its representation (BASE-14); ByteCount, Alignment
// and ByteOffset use 64 bits. Arithmetic either gives its exact result or
// throws InvalidArgument with result_does_not_fit; nothing wraps (BASE-18).
// A failed operation changes no operand.
#pragma once

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>

#include "gyldan/base/error.h"
#include "gyldan/base/number.h"

namespace gyldan::base {

namespace detail {

template <UnsignedRepresentation R> inline constexpr R largest = std::numeric_limits<R>::max();

// A word, which every object in store memory is aligned to at least.
inline constexpr std::uint64_t word_bytes = 8;

inline constexpr unsigned kibibyte_shift = 10;
inline constexpr unsigned mebibyte_shift = 20;

// count * 2^shift, refused when it does not fit R.
template <UnsignedRepresentation R> constexpr R scaled_up(R count, unsigned shift) {
    if (count == R{}) {
        return R{};
    }
    if (shift >= static_cast<unsigned>(std::numeric_limits<R>::digits) ||
        count > (largest<R> >> shift)) {
        throw InvalidArgument(ArgumentFault::result_does_not_fit);
    }
    return static_cast<R>(count << shift);
}

} // namespace detail

// A power of two that an offset can be aligned to.
template <UnsignedRepresentation R>
class BasicAlignment : public TypedNumber<BasicAlignment<R>, R> {
  public:
    template <class T> static constexpr BasicAlignment of() noexcept {
        static_assert(alignof(T) <= detail::largest<R>,
                      "the alignment does not fit the representation");
        return BasicAlignment(static_cast<R>(alignof(T)));
    }

    // Eight bytes.
    static constexpr BasicAlignment word() noexcept {
        static_assert(detail::word_bytes <= detail::largest<R>,
                      "a word does not fit the representation");
        return BasicAlignment(static_cast<R>(detail::word_bytes));
    }

    // Throws InvalidArgument, alignment_not_power_of_two, unless a power of two.
    static constexpr BasicAlignment bytes(R power_of_two) {
        if (!std::has_single_bit(power_of_two)) {
            throw InvalidArgument(ArgumentFault::alignment_not_power_of_two);
        }
        return BasicAlignment(power_of_two);
    }

    friend constexpr BasicAlignment stricter(BasicAlignment left, BasicAlignment right) noexcept {
        return left < right ? right : left;
    }

  private:
    friend struct NumberAccess;

    constexpr explicit BasicAlignment(R value) noexcept
        : TypedNumber<BasicAlignment<R>, R>(value) {}

    // Validates, so NumberAccess::make cannot make an alignment that is not
    // a power of two.
    static constexpr BasicAlignment from_representation(R value) {
        return bytes(value);
    }
};

// A number of bytes.
template <UnsignedRepresentation R>
class BasicByteCount : public TypedNumber<BasicByteCount<R>, R> {
  public:
    template <class T> static constexpr BasicByteCount of() noexcept {
        static_assert(sizeof(T) <= detail::largest<R>, "the size does not fit the representation");
        return BasicByteCount(static_cast<R>(sizeof(T)));
    }

    static constexpr BasicByteCount zero() noexcept {
        return BasicByteCount(R{});
    }

    // The one way to make a count from an integer (BASE-15).
    static constexpr BasicByteCount bytes(R count) noexcept {
        return BasicByteCount(count);
    }

    // Each throws InvalidArgument, result_does_not_fit, when the count of
    // bytes does not fit (BASE-18).
    static constexpr BasicByteCount kibibytes(R count) {
        return BasicByteCount(detail::scaled_up(count, detail::kibibyte_shift));
    }

    static constexpr BasicByteCount mebibytes(R count) {
        return BasicByteCount(detail::scaled_up(count, detail::mebibyte_shift));
    }

    constexpr bool is_zero() const noexcept {
        return this->raw() == R{};
    }

    // No count is a multiple of a zero count, and that answer takes no
    // division (BASE-17).
    constexpr bool is_multiple_of(BasicByteCount unit) const noexcept {
        return !unit.is_zero() && static_cast<R>(this->raw() % unit.raw()) == R{};
    }

    // Throws InvalidArgument, result_does_not_fit, when the sum does not fit.
    friend constexpr BasicByteCount operator+(BasicByteCount left, BasicByteCount right) {
        if (right.raw() > static_cast<R>(detail::largest<R> - left.raw())) {
            throw InvalidArgument(ArgumentFault::result_does_not_fit);
        }
        return BasicByteCount(static_cast<R>(left.raw() + right.raw()));
    }

  private:
    friend struct NumberAccess;

    constexpr explicit BasicByteCount(R value) noexcept
        : TypedNumber<BasicByteCount<R>, R>(value) {}

    static constexpr BasicByteCount from_representation(R value) noexcept {
        return BasicByteCount(value);
    }
};

// A position, in bytes from the start.
template <UnsignedRepresentation R>
class BasicByteOffset : public TypedNumber<BasicByteOffset<R>, R> {
  public:
    static constexpr BasicByteOffset zero() noexcept {
        return BasicByteOffset(R{});
    }

    // The one way to make an offset from an integer (BASE-15).
    static constexpr BasicByteOffset at(R bytes_from_start) noexcept {
        return BasicByteOffset(bytes_from_start);
    }

    constexpr bool is_aligned(BasicAlignment<R> alignment) const noexcept {
        return static_cast<R>(this->raw() & mask(alignment)) == R{};
    }

    // The first offset at or above this one that is aligned. Throws
    // InvalidArgument, result_does_not_fit, when that offset does not fit.
    constexpr BasicByteOffset aligned_up(BasicAlignment<R> alignment) const {
        const R low_bits = mask(alignment);
        if (this->raw() > static_cast<R>(detail::largest<R> - low_bits)) {
            throw InvalidArgument(ArgumentFault::result_does_not_fit);
        }
        return BasicByteOffset(
            static_cast<R>((this->raw() + low_bits) & static_cast<R>(~low_bits)));
    }

    // Throws InvalidArgument, result_does_not_fit, when the offset does not fit.
    friend constexpr BasicByteOffset operator+(BasicByteOffset offset, BasicByteCount<R> count) {
        const R bytes = NumberAccess::raw(count);
        if (bytes > static_cast<R>(detail::largest<R> - offset.raw())) {
            throw InvalidArgument(ArgumentFault::result_does_not_fit);
        }
        return BasicByteOffset(static_cast<R>(offset.raw() + bytes));
    }

    // The bytes from `from` up to `to`. Throws InvalidArgument,
    // distance_runs_downwards, when `to` is before `from`.
    friend constexpr BasicByteCount<R> distance(BasicByteOffset from, BasicByteOffset to) {
        if (to < from) {
            throw InvalidArgument(ArgumentFault::distance_runs_downwards);
        }
        return BasicByteCount<R>::bytes(static_cast<R>(to.raw() - from.raw()));
    }

  private:
    friend struct NumberAccess;

    constexpr explicit BasicByteOffset(R value) noexcept
        : TypedNumber<BasicByteOffset<R>, R>(value) {}

    static constexpr BasicByteOffset from_representation(R value) noexcept {
        return BasicByteOffset(value);
    }

    static constexpr R mask(BasicAlignment<R> alignment) noexcept {
        return static_cast<R>(NumberAccess::raw(alignment) - R{1});
    }
};

using Alignment = BasicAlignment<std::uint64_t>;
using ByteCount = BasicByteCount<std::uint64_t>;
using ByteOffset = BasicByteOffset<std::uint64_t>;

} // namespace gyldan::base
