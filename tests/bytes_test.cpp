// Bytes, views and the byte codec (BASE-30, BASE-32, BASE-33).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/base/byte_codec.h"
#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/bytes.h"
#include "gyldan/base/error.h"
#include "gyldan/base/uuid.h"
#include "gyldan/base/wire.h"

namespace {

using gyldan::base::append;
using gyldan::base::ArgumentFault;
using gyldan::base::ByteOffset;
using gyldan::base::Bytes;
using gyldan::base::ByteView;
using gyldan::base::InvalidArgument;
using gyldan::base::read;
using gyldan::base::read_uuid;
using gyldan::base::Uuid;
using gyldan::base::view_of;
using gyldan::base::WireI16;
using gyldan::base::WireI32;
using gyldan::base::WireI64;
using gyldan::base::WireI8;
using gyldan::base::WireU16;
using gyldan::base::WireU32;
using gyldan::base::WireU64;
using gyldan::base::WireU8;
using gyldan::base::write;
using gyldan::base::write_uuid;

constexpr std::uint64_t largest = std::numeric_limits<std::uint64_t>::max();

void expect_refused(const std::function<void()> &action, ArgumentFault reason) {
    try {
        action();
        ADD_FAILURE() << "not refused";
    } catch (const InvalidArgument &error) {
        EXPECT_EQ(error.reason(), reason);
    }
}

// The codec cannot be given a platform-sized type.
template <class Tag>
concept readable = requires(ByteView view) { read<Tag>(view, ByteOffset::zero()); };
static_assert(readable<WireU32>);
static_assert(!readable<std::uint32_t>);
static_assert(!readable<long>);
template <class Tag, class V>
concept writable = requires(Bytes bytes, V value) { write<Tag>(bytes, ByteOffset::zero(), value); };
static_assert(writable<WireU32, std::uint32_t>);
static_assert(writable<WireU32, std::uint16_t>);
static_assert(!writable<WireU32, int>);           // a signed value into an unsigned field
static_assert(!writable<WireU16, std::uint32_t>); // a narrower field
static_assert(!writable<WireU8, bool>);

template <class Tag, class V>
concept explicitly_writable =
    requires(Bytes bytes) { write<Tag, V>(bytes, ByteOffset::zero(), 0); };
static_assert(explicitly_writable<WireU8, const std::uint8_t>);
static_assert(!explicitly_writable<WireU8, const bool>);
static_assert(!explicitly_writable<WireI64, volatile char>);
static_assert(!explicitly_writable<WireI64, const volatile char16_t>);

TEST(Codec, EachWidthAtEveryOffsetIsBigEndian) {
    for (std::uint64_t at = 0; at < 9; ++at) {
        SCOPED_TRACE(at);
        Bytes bytes;
        write<WireU8>(bytes, ByteOffset::at(at), std::uint8_t{0xab});
        write<WireU16>(bytes, ByteOffset::at(at + 1), std::uint16_t{0x0102});
        write<WireU32>(bytes, ByteOffset::at(at + 3), std::uint32_t{0x03040506});
        write<WireU64>(bytes, ByteOffset::at(at + 7), std::uint64_t{0x0708090a0b0c0d0e});
        ASSERT_EQ(bytes.size(), at + 15);
        for (std::uint64_t gap = 0; gap < at; ++gap) {
            ASSERT_EQ(bytes[gap], 0) << "the gap is zero-filled";
        }
        const Bytes expected_tail{0xab, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                                  0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e};
        ASSERT_EQ(Bytes(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.end()),
                  expected_tail);
        EXPECT_EQ(read<WireU8>(bytes, ByteOffset::at(at)), 0xab);
        EXPECT_EQ(read<WireU16>(bytes, ByteOffset::at(at + 1)), 0x0102);
        EXPECT_EQ(read<WireU32>(bytes, ByteOffset::at(at + 3)), 0x03040506U);
        EXPECT_EQ(read<WireU64>(bytes, ByteOffset::at(at + 7)), 0x0708090a0b0c0d0eULL);
    }
}

TEST(Codec, SignedWidthsAreTwosComplement) {
    Bytes bytes;
    write<WireI8>(bytes, ByteOffset::zero(), std::int8_t{-1});
    write<WireI16>(bytes, ByteOffset::at(1), std::int16_t{-2});
    write<WireI32>(bytes, ByteOffset::at(3), std::numeric_limits<std::int32_t>::min());
    write<WireI64>(bytes, ByteOffset::at(7), std::int64_t{-3});
    const Bytes expected{0xff, 0xff, 0xfe, 0x80, 0x00, 0x00, 0x00, 0xff,
                         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfd};
    EXPECT_EQ(bytes, expected);
    EXPECT_EQ(read<WireI8>(bytes, ByteOffset::zero()), -1);
    EXPECT_EQ(read<WireI16>(bytes, ByteOffset::at(1)), -2);
    EXPECT_EQ(read<WireI32>(bytes, ByteOffset::at(3)), std::numeric_limits<std::int32_t>::min());
    EXPECT_EQ(read<WireI64>(bytes, ByteOffset::at(7)), -3);
}

TEST(Codec, UuidAsItsBytes) {
    const Uuid uuid = Uuid::parse("00112233-4455-6677-8899-aabbccddeeff");
    Bytes bytes{0x01};
    write_uuid(bytes, ByteOffset::at(1), uuid);
    ASSERT_EQ(bytes.size(), 17U);
    EXPECT_EQ(bytes[1], 0x00);
    EXPECT_EQ(bytes[16], 0xff);
    EXPECT_EQ(read_uuid(bytes, ByteOffset::at(1)), uuid);
}

TEST(Codec, OverwritesInPlace) {
    Bytes bytes(8, 0x55);
    write<WireU16>(bytes, ByteOffset::at(2), std::uint16_t{0xbeef});
    EXPECT_EQ(bytes, (Bytes{0x55, 0x55, 0xbe, 0xef, 0x55, 0x55, 0x55, 0x55}));
}

TEST(Codec, ReadsPastTheEndAreRefused) {
    const Bytes bytes(8, 0);
    expect_refused([&] { (void)read<WireU64>(bytes, ByteOffset::at(1)); },
                   ArgumentFault::read_past_end);
    expect_refused([&] { (void)read<WireU8>(bytes, ByteOffset::at(8)); },
                   ArgumentFault::read_past_end);
    expect_refused([&] { (void)read<WireU32>(bytes, ByteOffset::at(largest)); },
                   ArgumentFault::read_past_end);
    expect_refused([&] { (void)read<WireU32>(bytes, ByteOffset::at(largest - 2)); },
                   ArgumentFault::read_past_end);
    expect_refused([&] { (void)read_uuid(bytes, ByteOffset::zero()); },
                   ArgumentFault::read_past_end);
    expect_refused([] { (void)read<WireU8>(ByteView(), ByteOffset::zero()); },
                   ArgumentFault::read_past_end);
    EXPECT_EQ(read<WireU64>(bytes, ByteOffset::zero()), 0U);
    EXPECT_EQ(read<WireU8>(bytes, ByteOffset::at(7)), 0U);
}

TEST(Codec, WritesWhoseEndDoesNotFitAreRefusedAndChangeNothing) {
    Bytes bytes{1, 2, 3};
    expect_refused([&] { write<WireU32>(bytes, ByteOffset::at(largest - 1), std::uint32_t{7}); },
                   ArgumentFault::result_does_not_fit);
    expect_refused([&] { write_uuid(bytes, ByteOffset::at(largest), Uuid()); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(bytes, (Bytes{1, 2, 3}));
}

TEST(Bytes, ViewOfText) {
    const std::string text = "gyldan bytes";
    const ByteView view = view_of(text);
    ASSERT_EQ(view.size(), text.size());
    EXPECT_EQ(view.data(),
              reinterpret_cast<const std::uint8_t *>(text.data())); // borrowed, not copied
    EXPECT_EQ(view[0], 'g');
    EXPECT_TRUE(view_of(std::string_view()).empty());
    const std::string_view with_nul("a\0b", 3);
    EXPECT_EQ(view_of(with_nul).size(), 3U);
    EXPECT_EQ(view_of(with_nul)[1], 0);
}

TEST(Bytes, Append) {
    Bytes bytes{1, 2};
    append(bytes, view_of("xy"));
    EXPECT_EQ(bytes, (Bytes{1, 2, 'x', 'y'}));
    append(bytes, ByteView());
    EXPECT_EQ(bytes.size(), 4U);
    Bytes empty;
    append(empty, ByteView());
    EXPECT_TRUE(empty.empty());
}

TEST(Bytes, AppendAViewOfItself) {
    for (int round = 0; round < 12; ++round) {
        Bytes bytes{1, 2, 3, 4};
        bytes.shrink_to_fit(); // appending must grow, so the view's bytes move
        append(bytes, ByteView(bytes).subspan(1, 2));
        ASSERT_EQ(bytes, (Bytes{1, 2, 3, 4, 2, 3}));
        append(bytes, ByteView(bytes));
        ASSERT_EQ(bytes, (Bytes{1, 2, 3, 4, 2, 3, 1, 2, 3, 4, 2, 3}));
    }
}

} // namespace
