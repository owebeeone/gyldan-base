// Numbers with a fixed byte order (BASE-40 to BASE-48).
#include <array>
#include <bit>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/base/detail/host.h"
#include "gyldan/base/fixed.h"
#include "gyldan/base/plain_value.h"
#include "gyldan/base/wire.h"

namespace {

namespace base = gyldan::base;
using base::Fixed;
using base::FixedI16;
using base::FixedI32;
using base::FixedI64;
using base::FixedI8;
using base::FixedU16;
using base::FixedU32;
using base::FixedU64;
using base::FixedU8;
using base::Lossless;

// ---- BASE-41: layout

template <class F, class T>
constexpr bool has_layout_of =
    sizeof(F) == sizeof(T) && alignof(F) == alignof(T) && std::is_trivially_copyable_v<F> &&
    std::is_standard_layout_v<F> && std::has_unique_object_representations_v<F>;
static_assert(has_layout_of<FixedU8, std::uint8_t> && has_layout_of<FixedI8, std::int8_t>);
static_assert(has_layout_of<FixedU16, std::uint16_t> && has_layout_of<FixedI16, std::int16_t>);
static_assert(has_layout_of<FixedU32, std::uint32_t> && has_layout_of<FixedI32, std::int32_t>);
static_assert(has_layout_of<FixedU64, std::uint64_t> && has_layout_of<FixedI64, std::int64_t>);
static_assert(base::PlainValue<FixedU64>);

struct WireHeader {
    FixedU32 magic;
    FixedU16 version;
    FixedU8 kind;
    FixedI8 adjust;
    FixedU64 length;
    FixedI32 delta;
};

struct NativeHeader {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t kind;
    std::int8_t adjust;
    std::uint64_t length;
    std::int32_t delta;
};

static_assert(sizeof(WireHeader) == sizeof(NativeHeader) &&
              alignof(WireHeader) == alignof(NativeHeader));
static_assert(offsetof(WireHeader, length) == offsetof(NativeHeader, length));
static_assert(offsetof(WireHeader, delta) == offsetof(NativeHeader, delta));
static_assert(offsetof(WireHeader, kind) == offsetof(NativeHeader, kind));

// ---- BASE-42: only the fixed widths, named by tag

template <class T>
concept fixed_accepts = requires { typename Fixed<T>; } && std::is_class_v<Fixed<T>>;
static_assert(fixed_accepts<base::WireU64>);
static_assert(!fixed_accepts<long>);
static_assert(!fixed_accepts<unsigned long>);
static_assert(!fixed_accepts<int>);
static_assert(!fixed_accepts<std::uint64_t>); // a platform type under another name
static_assert(!fixed_accepts<std::size_t>);
static_assert(!fixed_accepts<char>);
static_assert(!fixed_accepts<bool>);

// ---- BASE-43: conversions judged by type alone

// Accepted pairs.
static_assert(Lossless<std::uint8_t, std::uint8_t> && Lossless<std::uint8_t, std::uint16_t>);
static_assert(Lossless<std::uint16_t, std::uint64_t> && Lossless<std::uint32_t, std::uint64_t>);
static_assert(Lossless<std::int8_t, std::int16_t> && Lossless<std::int32_t, std::int64_t>);
static_assert(Lossless<std::uint8_t, std::int16_t> && Lossless<std::uint16_t, std::int32_t>);
static_assert(Lossless<std::uint32_t, std::int64_t>);
static_assert(Lossless<unsigned, std::uint64_t>); // a literal of type unsigned
// Refused pairs.
static_assert(!Lossless<bool, std::uint8_t> && !Lossless<bool, std::int64_t>);
static_assert(!Lossless<std::int8_t, std::uint64_t>); // signed into unsigned
static_assert(!Lossless<int, std::uint32_t>);         // so `= 0` is refused; `= 0u` is not
static_assert(!Lossless<std::uint8_t, std::int8_t>);  // unsigned into signed, not wider
static_assert(!Lossless<std::uint64_t, std::int64_t>);
static_assert(!Lossless<std::uint32_t, std::int32_t>);
static_assert(!Lossless<std::uint16_t, std::uint8_t>); // narrower
static_assert(!Lossless<std::int64_t, std::int32_t>);
static_assert(!Lossless<std::uint64_t, std::uint32_t>);
static_assert(!Lossless<char, std::int16_t>); // a character, whose signedness varies

static_assert(std::is_constructible_v<FixedU32, std::uint16_t>);
static_assert(std::is_convertible_v<std::uint32_t, FixedU32>);
static_assert(!std::is_constructible_v<FixedU32, int>);
static_assert(!std::is_constructible_v<FixedU32, std::uint64_t>);
static_assert(!std::is_constructible_v<FixedI32, std::uint32_t>);
static_assert(std::is_constructible_v<FixedI64, std::uint32_t>);
static_assert(!std::is_constructible_v<FixedU8, bool>);
static_assert(!std::is_assignable_v<FixedU16 &, int>);
static_assert(std::is_assignable_v<FixedU16 &, std::uint8_t>);
// From another fixed-order number.
static_assert(std::is_constructible_v<FixedU64, FixedU32>);
static_assert(std::is_constructible_v<FixedI32, FixedU16>);
static_assert(!std::is_constructible_v<FixedU32, FixedU64>);
static_assert(!std::is_constructible_v<FixedU32, FixedI16>);
static_assert(!std::is_constructible_v<FixedI16, FixedU16>);
static_assert(std::is_assignable_v<FixedU64 &, FixedU16>);
static_assert(!std::is_assignable_v<FixedU16 &, FixedU64>);
// Compound operands follow the same rule; shifts take any integer.
template <class F, class V>
concept adds = requires(F f, V v) { f += v; };
static_assert(adds<FixedU32, std::uint8_t> && adds<FixedU32, FixedU16>);
static_assert(!adds<FixedU32, int> && !adds<FixedU32, FixedI8> && !adds<FixedU16, std::uint32_t>);
template <class F, class V>
concept shifts = requires(F f, V v) {
    f <<= v;
    f >>= v;
};
static_assert(shifts<FixedU32, int> && shifts<FixedU8, std::uint64_t> && shifts<FixedI16, FixedU8>);
static_assert(!shifts<FixedU32, bool>);

// ---- BASE-46: hosts

static_assert(base::detail::is_supported_host(std::endian::little, 8));
static_assert(base::detail::is_supported_host(std::endian::big, 8));
static_assert(!base::detail::is_supported_host(std::endian::little, 9));
static_assert(!base::detail::is_supported_host(std::endian::big, 16));
static_assert(!base::detail::is_supported_host(static_cast<std::endian>(0x5eed),
                                               8)); // neither order

// ---- BASE-48: zero when made with no value; usable at compile time

static_assert(FixedU64().value() == 0);
static_assert(FixedI16(std::int16_t{-7}).value() == -7);
static_assert(FixedU32(std::uint32_t{0x01020304}).encoded() == FixedU32::Encoded{1, 2, 3, 4});

// The bytes in memory of `word` on a host whose byte order is `Order`.
template <std::endian Order, class Word> std::vector<std::uint8_t> memory_of(Word word) {
    std::vector<std::uint8_t> bytes(sizeof(Word));
    for (std::size_t index = 0; index < sizeof(Word); ++index) {
        const std::size_t significance =
            Order == std::endian::little ? index : sizeof(Word) - 1 - index;
        bytes[index] =
            static_cast<std::uint8_t>(static_cast<std::uint64_t>(word) >> (8 * significance));
    }
    return bytes;
}

TEST(Fixed, SameBytesOnALittleAndABigEndianHost) {
    // The conversion each host makes, applied to a host of each order: the
    // bytes in memory are the same big-endian bytes.
    const std::uint32_t value = 0x0a0b0c0d;
    const std::vector<std::uint8_t> big_endian{0x0a, 0x0b, 0x0c, 0x0d};
    const auto little_word = base::detail::big_endian_word<std::endian::little>(value);
    const auto big_word = base::detail::big_endian_word<std::endian::big>(value);
    EXPECT_EQ(memory_of<std::endian::little>(little_word), big_endian);
    EXPECT_EQ(memory_of<std::endian::big>(big_word), big_endian);
    EXPECT_EQ(base::detail::big_endian_word<std::endian::little>(little_word),
              value); // its own inverse
    // And this host stores those bytes.
    const FixedU32 fixed = value;
    std::array<std::uint8_t, 4> stored{};
    std::memcpy(stored.data(), &fixed, stored.size());
    EXPECT_EQ(std::vector<std::uint8_t>(stored.begin(), stored.end()), big_endian);
}

TEST(Fixed, EncodedBytesOutAndIn) {
    FixedU64 value = std::uint64_t{0x0102030405060708};
    EXPECT_EQ(value.encoded(), (FixedU64::Encoded{1, 2, 3, 4, 5, 6, 7, 8}));
    value.set_encoded(FixedU64::Encoded{0x80, 0, 0, 0, 0, 0, 0, 0x01});
    EXPECT_EQ(value.value(), 0x8000000000000001ULL);
    FixedI16 negative = std::int16_t{-2};
    EXPECT_EQ(negative.encoded(), (FixedI16::Encoded{0xff, 0xfe}));
    FixedU8 small = std::uint8_t{0x7f};
    EXPECT_EQ(small.encoded(), (FixedU8::Encoded{0x7f}));
}

TEST(Fixed, BytesNoCodeConstructedAreReadAsTheirNumber) {
    // Bytes as a file or another process left them, with no constructor run.
    alignas(8) std::byte storage[sizeof(WireHeader)];
    const std::uint8_t image[] = {0xca, 0xfe, 0xba, 0xbe, 0x00, 0x02, 0x07, 0xfe, 0, 0, 0, 0,
                                  0,    0,    0x01, 0x00, 0xff, 0xff, 0xff, 0xfd, 0, 0, 0, 0};
    static_assert(sizeof(image) == sizeof(WireHeader));
    std::memcpy(storage, image, sizeof(image));
    const WireHeader *header = std::launder(reinterpret_cast<const WireHeader *>(storage));
    EXPECT_EQ(header->magic.value(), 0xcafebabeU);
    EXPECT_EQ(header->version, 2);
    EXPECT_EQ(header->kind, 7);
    EXPECT_EQ(header->adjust, -2);
    EXPECT_EQ(header->length, 256U);
    EXPECT_EQ(header->delta, -3);
}

TEST(Fixed, ConversionsAndZero) {
    const FixedU64 zero;
    EXPECT_EQ(zero.value(), 0U);
    const FixedU16 narrow = std::uint16_t{0xbeef};
    const FixedU64 wide = narrow;
    EXPECT_EQ(wide.value(), 0xbeefU);
    const FixedI32 from_unsigned = FixedU16(std::uint16_t{0xffff});
    EXPECT_EQ(from_unsigned.value(), 0xffff);
    FixedI64 assigned;
    assigned = FixedI8(std::int8_t{-128});
    EXPECT_EQ(assigned.value(), -128);
    const std::uint16_t read_back = narrow; // converts to the integer it holds
    EXPECT_EQ(read_back, 0xbeef);
}

// ---- BASE-45: arithmetic against the same operation on a built-in integer,
// with an independent modulo-2^N oracle for +, -, * and the increments.

template <class Tag> class FixedArithmetic : public ::testing::Test {};

using Tags = ::testing::Types<base::WireU8, base::WireU16, base::WireU32, base::WireU64,
                              base::WireI8, base::WireI16, base::WireI32, base::WireI64>;
TYPED_TEST_SUITE(FixedArithmetic, Tags);

template <class T> std::vector<T> samples() {
    using L = std::numeric_limits<T>;
    std::vector<T> values{L::min(),
                          static_cast<T>(L::min() + 1),
                          static_cast<T>(L::max() - 1),
                          L::max(),
                          T{0},
                          T{1},
                          T{2},
                          T{3},
                          T{7},
                          static_cast<T>(L::max() / 2),
                          static_cast<T>(L::max() / 3 + 1)};
    if constexpr (std::is_signed_v<T>) {
        values.push_back(T{-1});
        values.push_back(T{-2});
        values.push_back(static_cast<T>(L::min() / 2));
    }
    return values;
}

// The result of N-bit two's-complement arithmetic, computed on 64-bit
// unsigned bits and read back as T.
template <class T> T modulo(std::uint64_t bits) {
    using U = std::make_unsigned_t<T>;
    return std::bit_cast<T>(static_cast<U>(bits));
}

template <class T> std::uint64_t bits_of(T value) {
    return static_cast<std::uint64_t>(std::bit_cast<std::make_unsigned_t<T>>(value));
}

TYPED_TEST(FixedArithmetic, CompoundAssignmentAndIncrement) {
    using F = Fixed<TypeParam>;
    using T = typename F::value_type;
    constexpr int width = std::numeric_limits<std::make_unsigned_t<T>>::digits;
    for (const T a : samples<T>()) {
        for (const T b : samples<T>()) {
            F f = a;
            f += b;
            ASSERT_EQ(f.value(), modulo<T>(bits_of(a) + bits_of(b)));
            f = a;
            f -= b;
            ASSERT_EQ(f.value(), modulo<T>(bits_of(a) - bits_of(b)));
            f = a;
            f *= b;
            ASSERT_EQ(f.value(), modulo<T>(bits_of(a) * bits_of(b)));
            f = a;
            f &= b;
            ASSERT_EQ(f.value(), static_cast<T>(a & b));
            f = a;
            f |= b;
            ASSERT_EQ(f.value(), static_cast<T>(a | b));
            f = a;
            f ^= b;
            ASSERT_EQ(f.value(), static_cast<T>(a ^ b));
            const bool undefined_division =
                b == T{0} || (std::is_signed_v<T> && a == std::numeric_limits<T>::min() &&
                              b == static_cast<T>(-1));
            if (!undefined_division) {
                f = a;
                f /= b;
                ASSERT_EQ(f.value(), static_cast<T>(a / b));
                f = a;
                f %= b;
                ASSERT_EQ(f.value(), static_cast<T>(a % b));
            }
            // An operand that is itself a Fixed.
            f = a;
            f += F(b);
            ASSERT_EQ(f.value(), modulo<T>(bits_of(a) + bits_of(b)));
        }
        for (int shift = 0; shift < width; ++shift) {
            F f = a;
            f <<= shift;
            ASSERT_EQ(f.value(), modulo<T>(bits_of(a) << shift)) << +a << " << " << shift;
            f = a;
            f >>= shift;
            ASSERT_EQ(f.value(), static_cast<T>(a >> shift)) << +a << " >> " << shift;
        }
        F f = a;
        EXPECT_EQ(++f, modulo<T>(bits_of(a) + 1));
        f = a;
        EXPECT_EQ(--f, modulo<T>(bits_of(a) - 1));
        f = a;
        EXPECT_EQ(f++, a);
        EXPECT_EQ(f.value(), modulo<T>(bits_of(a) + 1));
        f = a;
        EXPECT_EQ(f--, a);
        EXPECT_EQ(f.value(), modulo<T>(bits_of(a) - 1));
    }
}

TYPED_TEST(FixedArithmetic, WrapsAtTheLimits) {
    using F = Fixed<TypeParam>;
    using T = typename F::value_type;
    F top = std::numeric_limits<T>::max();
    ++top;
    EXPECT_EQ(top.value(), std::numeric_limits<T>::min());
    F bottom = std::numeric_limits<T>::min();
    bottom--;
    EXPECT_EQ(bottom.value(), std::numeric_limits<T>::max());
}

} // namespace
