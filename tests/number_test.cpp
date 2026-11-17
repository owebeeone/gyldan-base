// The typed-number machinery (BASE-10, BASE-11, BASE-12, BASE-14, BASE-16).
#include <concepts>
#include <cstdint>
#include <type_traits>

#include <gtest/gtest.h>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/error.h"
#include "gyldan/base/number.h"

namespace {

using gyldan::base::Alignment;
using gyldan::base::ArgumentFault;
using gyldan::base::ByteCount;
using gyldan::base::ByteOffset;
using gyldan::base::InvalidArgument;
using gyldan::base::NumberAccess;
using gyldan::base::TypedNumber;
using gyldan::base::UnsignedTypedNumber;

// A typed number owned by another repository, over a narrow representation,
// that can be read and made back: what a structure indexed by it needs.
class SlotNumber : public TypedNumber<SlotNumber, std::uint16_t> {
  public:
    static constexpr SlotNumber first() noexcept {
        return SlotNumber(0);
    }

    constexpr SlotNumber next() const noexcept {
        return SlotNumber(static_cast<std::uint16_t>(raw() + 1U));
    }

  private:
    friend struct NumberAccess;

    constexpr explicit SlotNumber(std::uint16_t value) noexcept : TypedNumber(value) {}

    static constexpr SlotNumber from_representation(std::uint16_t value) noexcept {
        return SlotNumber(value);
    }
};

// A typed number whose author allows no making back.
class SealedNumber : public TypedNumber<SealedNumber, std::uint32_t> {
  public:
    static constexpr SealedNumber one() noexcept {
        return SealedNumber(1);
    }

  private:
    constexpr explicit SealedNumber(std::uint32_t value) noexcept : TypedNumber(value) {}
};

// Looks like a typed number but is not one.
struct Impostor {
    using representation = std::uint64_t;
    std::uint64_t value;
};

// BASE-10: a typed number compares only with its own type.
static_assert(std::totally_ordered<ByteCount>);
static_assert(!std::equality_comparable_with<ByteCount, ByteOffset>);
static_assert(!std::equality_comparable_with<ByteCount, Alignment>);
static_assert(!std::equality_comparable_with<ByteCount, std::uint64_t>);
static_assert(!std::equality_comparable_with<SlotNumber, std::uint16_t>);
static_assert(!std::totally_ordered_with<ByteOffset, std::uint64_t>);

// BASE-10, BASE-15: no conversion to or from a built-in integer or another
// typed number, and no public constructor from one.
static_assert(!std::is_convertible_v<std::uint64_t, ByteCount>);
static_assert(!std::is_constructible_v<ByteCount, std::uint64_t>);
static_assert(!std::is_constructible_v<ByteOffset, std::uint64_t>);
static_assert(!std::is_constructible_v<Alignment, std::uint64_t>);
static_assert(!std::is_convertible_v<ByteCount, std::uint64_t>);
static_assert(!std::is_constructible_v<std::uint64_t, ByteCount>);
static_assert(!std::is_convertible_v<ByteCount, ByteOffset>);
static_assert(!std::is_constructible_v<ByteOffset, ByteCount>);
static_assert(!std::is_constructible_v<SlotNumber, std::uint16_t>);

// BASE-11: no public way to read the representation.
template <class T>
concept has_public_raw = requires(const T &number) { number.raw(); };
template <class T>
concept has_public_value = requires(const T &number) { number.value(); };
static_assert(!has_public_raw<ByteCount> && !has_public_value<ByteCount>);
static_assert(!has_public_raw<SlotNumber> && !has_public_value<SlotNumber>);

// BASE-12: the machinery gives comparison and nothing else.
template <class T>
concept has_arithmetic = requires(T a, T b) { a + b; } || requires(T a, T b) {
    a - b;
} || requires(T a, T b) { a *b; } || requires(T a) { ++a; } || requires(T a) { -a; };
static_assert(!has_arithmetic<SlotNumber>);
static_assert(!has_arithmetic<ByteOffset>); // an offset adds a count, not another offset
static_assert(!has_arithmetic<Alignment>);
template <class T>
concept adds_an_integer = requires(T number) { number + std::uint64_t{1}; };
static_assert(!adds_an_integer<ByteCount>);

// BASE-16: the concept for a typed number over an unsigned integer.
static_assert(UnsignedTypedNumber<SlotNumber>);
static_assert(UnsignedTypedNumber<ByteCount>);
static_assert(UnsignedTypedNumber<ByteOffset>);
static_assert(UnsignedTypedNumber<Alignment>);
static_assert(!UnsignedTypedNumber<SealedNumber>); // cannot be made back
static_assert(!UnsignedTypedNumber<std::uint64_t>);
static_assert(!UnsignedTypedNumber<std::int64_t>);
static_assert(!UnsignedTypedNumber<Impostor>);
static_assert(!UnsignedTypedNumber<const SlotNumber &>);

// The representation is a template parameter: a signed one is refused.
template <class R>
concept typed_number_accepts = requires { typename TypedNumber<SlotNumber, R>; } &&
                               std::is_class_v<TypedNumber<SlotNumber, R>>;
static_assert(typed_number_accepts<std::uint8_t>);
static_assert(!typed_number_accepts<std::int16_t>);
static_assert(!typed_number_accepts<bool>);

TEST(TypedNumber, IndexRoundTripThroughNumberAccess) {
    // What a structure indexed by a typed number does: read the number, and
    // make one back of the same type, through NumberAccess alone.
    SlotNumber slot = SlotNumber::first();
    for (int step = 0; step < 300; ++step) {
        const std::uint16_t index = NumberAccess::raw(slot);
        const SlotNumber again = NumberAccess::make<SlotNumber>(index);
        ASSERT_EQ(again, slot);
        slot = slot.next();
    }
    EXPECT_EQ(NumberAccess::raw(slot), std::uint16_t{300});
}

TEST(TypedNumber, NarrowRepresentationWrapsWhereItsAuthorLetsIt) {
    // SlotNumber::next wraps by its author's choice; the machinery adds nothing.
    SlotNumber slot = NumberAccess::make<SlotNumber>(std::uint16_t{0xffff});
    EXPECT_EQ(slot.next(), SlotNumber::first());
}

TEST(TypedNumber, MakingAnAlignmentBackStillValidates) {
    EXPECT_EQ(NumberAccess::make<Alignment>(std::uint64_t{16}), Alignment::bytes(16));
    try {
        (void)NumberAccess::make<Alignment>(std::uint64_t{12});
        ADD_FAILURE() << "an alignment of 12 was made";
    } catch (const InvalidArgument &error) {
        EXPECT_EQ(error.reason(), ArgumentFault::alignment_not_power_of_two);
    }
}

TEST(TypedNumber, OrderIsTheOrderOfTheRepresentation) {
    EXPECT_LT(ByteCount::bytes(1), ByteCount::bytes(2));
    EXPECT_EQ(ByteCount::bytes(7), ByteCount::bytes(7));
    EXPECT_GT(ByteOffset::at(10), ByteOffset::at(9));
    constexpr auto order = SlotNumber::first() <=> SlotNumber::first().next();
    static_assert(order == std::strong_ordering::less);
}

} // namespace
