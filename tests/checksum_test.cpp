// CRC-32C and SHA-256 (BASE-31), against the published vectors, in one call
// and incrementally at every split.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/base/byte_codec.h"
#include "gyldan/base/bytes.h"
#include "gyldan/base/crc32c.h"
#include "gyldan/base/number.h"
#include "gyldan/base/sha256.h"
#include "gyldan/base/uuid.h"

namespace {

using gyldan::base::Bytes;
using gyldan::base::ByteView;
using gyldan::base::Checksum32;
using gyldan::base::Crc32c;
using gyldan::base::NumberAccess;
using gyldan::base::Sha256;
using gyldan::base::view_of;

std::uint32_t crc_of(ByteView bytes) {
    return NumberAccess::raw(Crc32c::of(bytes));
}

std::string hex(const Sha256::Digest &digest) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string text;
    for (const std::uint8_t byte : digest) {
        text.push_back(digits[byte >> 4]);
        text.push_back(digits[byte & 0x0f]);
    }
    return text;
}

Bytes counting(std::size_t count, int first, int step) {
    Bytes bytes(count);
    for (std::size_t index = 0; index < count; ++index) {
        bytes[index] = static_cast<std::uint8_t>(first + step * static_cast<int>(index));
    }
    return bytes;
}

TEST(Crc32c, Rfc3720Vectors) {
    EXPECT_EQ(crc_of(Bytes(32, 0x00)), 0x8a9136aaU);
    EXPECT_EQ(crc_of(Bytes(32, 0xff)), 0x62a8ab43U);
    EXPECT_EQ(crc_of(counting(32, 0, 1)), 0x46dd794eU);
    EXPECT_EQ(crc_of(counting(32, 31, -1)), 0x113fdb5cU);
    EXPECT_EQ(crc_of(view_of("123456789")), 0xe3069283U);
    EXPECT_EQ(crc_of(ByteView()), 0x00000000U);
}

TEST(Crc32c, IncrementalAtEverySplit) {
    const Bytes bytes = counting(100, 7, 13);
    const Checksum32 whole = Crc32c::of(bytes);
    for (std::size_t first = 0; first <= bytes.size(); ++first) {
        for (std::size_t second = first; second <= bytes.size(); second += 7) {
            Crc32c crc;
            crc.add(ByteView(bytes).first(first));
            crc.add(ByteView(bytes).subspan(first, second - first));
            crc.add(ByteView(bytes).subspan(second));
            ASSERT_EQ(crc.value(), whole) << first << "," << second;
        }
    }
}

TEST(Crc32c, ValueDoesNotResetTheState) {
    Crc32c crc;
    crc.add(view_of("1234"));
    const Checksum32 partial = crc.value();
    EXPECT_EQ(crc.value(), partial);
    crc.add(view_of("56789"));
    EXPECT_EQ(NumberAccess::raw(crc.value()), 0xe3069283U);
}

TEST(Crc32c, ComputedAtCompileTime) {
    constexpr std::array<std::uint8_t, 9> text{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    constexpr Checksum32 checksum = Crc32c::of(text);
    static_assert(NumberAccess::raw(checksum) == 0xe3069283U);
}

TEST(Crc32c, WrittenBigEndianThroughTheCodec) {
    Bytes record;
    gyldan::base::write<gyldan::base::WireU32>(record, gyldan::base::ByteOffset::zero(),
                                               NumberAccess::raw(Crc32c::of(view_of("123456789"))));
    EXPECT_EQ(record, (Bytes{0xe3, 0x06, 0x92, 0x83}));
    const Checksum32 back = NumberAccess::make<Checksum32>(
        gyldan::base::read<gyldan::base::WireU32>(record, gyldan::base::ByteOffset::zero()));
    EXPECT_EQ(back, Crc32c::of(view_of("123456789")));
}

TEST(Sha256, Fips180Vectors) {
    EXPECT_EQ(hex(Sha256::of(ByteView())),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(hex(Sha256::of(view_of("abc"))),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(hex(Sha256::of(view_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    EXPECT_EQ(
        hex(Sha256::of(view_of("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
                               "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu"))),
        "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
}

TEST(Sha256, BlockBoundaries) {
    // 55 bytes pad within one block; 56 need a second; 64 fill one exactly.
    EXPECT_EQ(hex(Sha256::of(Bytes(55, 'a'))),
              "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
    EXPECT_EQ(hex(Sha256::of(Bytes(56, 'a'))),
              "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
    EXPECT_EQ(hex(Sha256::of(Bytes(64, 'a'))),
              "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
}

TEST(Sha256, OneMillionAIncrementally) {
    Sha256 hash;
    const Bytes chunk(1000, 'a');
    for (int count = 0; count < 1000; ++count) {
        hash.add(chunk);
    }
    EXPECT_EQ(hex(hash.finish()),
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(Sha256, IncrementalAtEverySplit) {
    const Bytes bytes = counting(150, 3, 11);
    const Sha256::Digest whole = Sha256::of(bytes);
    for (std::size_t first = 0; first <= bytes.size(); ++first) {
        for (std::size_t second = first; second <= bytes.size(); second += 9) {
            Sha256 hash;
            hash.add(ByteView(bytes).first(first));
            hash.add(ByteView(bytes).subspan(first, second - first));
            hash.add(ByteView(bytes).subspan(second));
            ASSERT_EQ(hash.finish(), whole) << first << "," << second;
        }
    }
}

TEST(Sha256, FinishIsRepeatableAndInputCanContinue) {
    Sha256 hash;
    hash.add(view_of("ab"));
    const Sha256::Digest partial = hash.finish();
    EXPECT_EQ(hash.finish(), partial);
    hash.add(view_of("c"));
    EXPECT_EQ(hex(hash.finish()),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256, ComputedAtCompileTime) {
    constexpr std::array<std::uint8_t, 3> abc{'a', 'b', 'c'};
    constexpr Sha256::Digest digest = Sha256::of(abc);
    static_assert(digest[0] == 0xba && digest[31] == 0xad);
}

} // namespace
