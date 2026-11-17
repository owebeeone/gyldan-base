// Numbers with a fixed byte order: big-endian on every machine (BASE-40 to
// BASE-48).
//
// A Fixed is plain data with the size and alignment of the integer it holds,
// so a header written with Fixed fields has the layout of the same header
// written with built-in integers, and bytes that no code constructed are read
// as the number they hold. Every read is one load of its word and every write
// one store, through a relaxed std::atomic_ref: never torn, split or merged.
// That gives no ordering between threads; a Fixed is not a way to
// synchronise, and copying a whole one is an ordinary copy (BASE-44).
#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "gyldan/base/detail/host.h"
#include "gyldan/base/wire.h"

namespace gyldan::base {

template <WireTag Tag> class Fixed;

namespace detail {

template <class T> struct fixed_value {
    using type = T;
};

template <WireTag Tag> struct fixed_value<Fixed<Tag>> {
    using type = typename Tag::type;
};

// The integer an operand stands for: itself, or the value type of a Fixed.
template <class T> using operand_value_t = typename fixed_value<std::remove_cvref_t<T>>::type;

template <class T>
concept IsFixed = !std::same_as<operand_value_t<T>, std::remove_cvref_t<T>>;

} // namespace detail

// A right-hand operand of +=, -=, *=, /=, %=, &=, |= and ^= into a T: an
// integer or a Fixed that converts to T without loss (BASE-45, BASE-43).
template <class Operand, class T>
concept LosslessOperand = Lossless<detail::operand_value_t<Operand>, T>;

// A shift count: any integer or Fixed. It is not stored, so it needs no
// lossless rule.
template <class Operand>
concept ShiftCount = detail::NumericInteger<detail::operand_value_t<Operand>>;

template <WireTag Tag> class Fixed {
  public:
    using value_type = typename Tag::type;
    using Encoded = std::array<std::uint8_t, sizeof(value_type)>;

    // Zero (BASE-48).
    constexpr Fixed() noexcept = default;

    // From an integer that converts without loss (BASE-43); anything else
    // fails to compile.
    template <class V>
        requires Lossless<V, value_type>
    constexpr Fixed(V value) noexcept {
        store(static_cast<value_type>(value));
    }

    template <WireTag Other>
        requires(!std::same_as<Other, Tag> && Lossless<typename Other::type, value_type>)
    constexpr Fixed(const Fixed<Other> &other) noexcept {
        store(static_cast<value_type>(other.value()));
    }

    template <class V>
        requires Lossless<V, value_type>
    constexpr Fixed &operator=(V value) noexcept {
        store(static_cast<value_type>(value));
        return *this;
    }

    template <WireTag Other>
        requires(!std::same_as<Other, Tag> && Lossless<typename Other::type, value_type>)
    constexpr Fixed &operator=(const Fixed<Other> &other) noexcept {
        store(static_cast<value_type>(other.value()));
        return *this;
    }

    // One load.
    constexpr value_type value() const noexcept {
        return std::bit_cast<value_type>(wire_to_value(load_word()));
    }

    constexpr operator value_type() const noexcept {
        return value();
    }

    // The encoded bytes, most significant first, from one load (BASE-47).
    constexpr Encoded encoded() const noexcept {
        return std::bit_cast<Encoded>(load_word());
    }

    // Sets the encoded bytes, most significant first, with one store.
    constexpr void set_encoded(const Encoded &encoded) noexcept {
        store_word(std::bit_cast<Word>(encoded));
    }

    // Compound assignment (BASE-45): each is one load and one store, not one
    // indivisible update. +, -, *, ++ and -- wrap modulo 2^N, for signed types
    // too. Division by zero, the most negative value divided by -1, and a
    // shift count at or past the width are preconditions, as for a built-in
    // integer.
    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator+=(const Operand &operand) noexcept {
        store(from_wide(to_wide(value()) + to_wide(operand_value(operand))));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator-=(const Operand &operand) noexcept {
        store(from_wide(to_wide(value()) - to_wide(operand_value(operand))));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator*=(const Operand &operand) noexcept {
        store(from_wide(to_wide(value()) * to_wide(operand_value(operand))));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator/=(const Operand &operand) noexcept {
        store(static_cast<value_type>(value() / operand_value(operand)));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator%=(const Operand &operand) noexcept {
        store(static_cast<value_type>(value() % operand_value(operand)));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator&=(const Operand &operand) noexcept {
        store(static_cast<value_type>(value() & operand_value(operand)));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator|=(const Operand &operand) noexcept {
        store(static_cast<value_type>(value() | operand_value(operand)));
        return *this;
    }

    template <LosslessOperand<value_type> Operand>
    constexpr Fixed &operator^=(const Operand &operand) noexcept {
        store(static_cast<value_type>(value() ^ operand_value(operand)));
        return *this;
    }

    template <ShiftCount Count> constexpr Fixed &operator<<=(const Count &count) noexcept {
        store(from_wide(to_wide(value()) << shift_value(count)));
        return *this;
    }

    template <ShiftCount Count> constexpr Fixed &operator>>=(const Count &count) noexcept {
        store(static_cast<value_type>(value() >> shift_value(count)));
        return *this;
    }

    constexpr Fixed &operator++() noexcept {
        store(from_wide(to_wide(value()) + wide_one));
        return *this;
    }

    constexpr Fixed &operator--() noexcept {
        store(from_wide(to_wide(value()) - wide_one));
        return *this;
    }

    // The postfix forms give the previous value, as for a built-in integer.
    constexpr value_type operator++(int) noexcept {
        const value_type previous = value();
        store(from_wide(to_wide(previous) + wide_one));
        return previous;
    }

    constexpr value_type operator--(int) noexcept {
        const value_type previous = value();
        store(from_wide(to_wide(previous) - wide_one));
        return previous;
    }

  private:
    using Word = std::make_unsigned_t<value_type>;
    // Unsigned and at least as wide as unsigned int, so wrapping arithmetic
    // never promotes to a signed int that could overflow.
    using Wide = std::common_type_t<Word, unsigned int>;
    static constexpr Wide wide_one = 1;

    // BASE-44: one instruction per access, or refused when instantiated.
    static_assert(std::atomic_ref<Word>::is_always_lock_free,
                  "this target cannot read or write this width without a lock");
    static_assert(sizeof(Word) <= sizeof(void *),
                  "a width wider than the machine word is not one load or store on this target");
    static_assert(
        std::atomic_ref<Word>::required_alignment <= alignof(Word),
        "this target needs a stricter alignment for one-instruction access than the integer has");

    static constexpr Wide to_wide(value_type value) noexcept {
        return static_cast<Wide>(std::bit_cast<Word>(value));
    }

    static constexpr value_type from_wide(Wide bits) noexcept {
        return std::bit_cast<value_type>(static_cast<Word>(bits));
    }

    template <class Operand>
    static constexpr value_type operand_value(const Operand &operand) noexcept {
        if constexpr (detail::IsFixed<Operand>) {
            return static_cast<value_type>(operand.value());
        } else {
            return static_cast<value_type>(operand);
        }
    }

    template <class Count>
    static constexpr detail::operand_value_t<Count> shift_value(const Count &count) noexcept {
        if constexpr (detail::IsFixed<Count>) {
            return count.value();
        } else {
            return count;
        }
    }

    static constexpr Word wire_to_value(Word word) noexcept {
        return detail::big_endian_word<std::endian::native>(word);
    }

    constexpr Word load_word() const noexcept {
        if (std::is_constant_evaluated()) {
            return word_;
        } else {
            // A relaxed load writes nothing; atomic_ref needs a non-const
            // object until C++26.
            return std::atomic_ref<Word>(const_cast<Word &>(word_)).load(std::memory_order_relaxed);
        }
    }

    constexpr void store_word(Word word) noexcept {
        if (std::is_constant_evaluated()) {
            word_ = word;
        } else {
            std::atomic_ref<Word>(word_).store(word, std::memory_order_relaxed);
        }
    }

    constexpr void store(value_type value) noexcept {
        store_word(detail::big_endian_word<std::endian::native>(std::bit_cast<Word>(value)));
    }

    // The big-endian bit pattern: its bytes in memory are the stored bytes.
    Word word_{};
};

using FixedU8 = Fixed<WireU8>;
using FixedU16 = Fixed<WireU16>;
using FixedU32 = Fixed<WireU32>;
using FixedU64 = Fixed<WireU64>;
using FixedI8 = Fixed<WireI8>;
using FixedI16 = Fixed<WireI16>;
using FixedI32 = Fixed<WireI32>;
using FixedI64 = Fixed<WireI64>;

} // namespace gyldan::base
