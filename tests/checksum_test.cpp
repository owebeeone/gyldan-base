// CRC-32C and SHA-256 (BASE-31), against the published vectors, in one call
// and incrementally at every split.
#include <algorithm>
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
#include "gyldan/base/detail/crc32c_hardware.h"
#include "gyldan/base/detail/crc32c_portable.h"
#include "gyldan/base/number.h"
#include "gyldan/base/sha256.h"
#include "gyldan/base/uuid.h"

namespace {

namespace detail = gyldan::base::detail;

using gyldan::base::Bytes;
using gyldan::base::ByteView;
using gyldan::base::Checksum32;
using gyldan::base::Crc32c;
using gyldan::base::NumberAccess;
using gyldan::base::Sha256;
using gyldan::base::view_of;

// The lengths at which the instructions' lanes change: three long lanes and
// three short lanes.
const std::size_t long_group = detail::crc32c_lane_count * detail::crc32c_long_lane.bytes();
const std::size_t short_group = detail::crc32c_lane_count * detail::crc32c_short_lane.bytes();

std::uint32_t crc_of(ByteView bytes) {
    return NumberAccess::raw(Crc32c::of(bytes));
}

// Independent, bit-at-a-time oracle: no production lookup tables or block logic.
constexpr std::uint32_t bitwise_crc(ByteView bytes) {
    std::uint32_t state = 0xffffffffU;
    for (const auto byte : bytes) {
        state ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit) {
            const auto mask = std::uint32_t{0} - (state & 1U);
            state = (state >> 1) ^ (0x82f63b78U & mask);
        }
    }
    return ~state;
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

Bytes scrambled(std::size_t count) {
    Bytes bytes(count);
    std::uint32_t seed = 0x2545f491U;
    for (auto &byte : bytes) {
        seed = seed * 1664525U + 1013904223U;
        byte = static_cast<std::uint8_t>(seed >> 24);
    }
    return bytes;
}

// Each length a lane boundary can fall near, and the lengths just around it.
std::vector<std::size_t> lengths_around_lane_groups() {
    std::vector<std::size_t> lengths;
    for (const std::size_t group : {short_group, 2 * short_group, long_group,
                                    long_group + short_group, 2 * long_group + 5 * short_group}) {
        for (std::size_t length = group - 9; length <= group + 9; ++length) {
            lengths.push_back(length);
        }
    }
    return lengths;
}

// Registers to continue from: empty, full, single bits and a mixture.
constexpr std::array<std::uint32_t, 6> starting_registers{0x00000000U, 0xffffffffU, 0x00000001U,
                                                          0x80000000U, 0x319e71a5U, 0xe3069283U};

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
    constexpr auto blocks = [] {
        std::array<std::uint8_t, 25> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            bytes[i] = static_cast<std::uint8_t>(i * 7);
        }
        return bytes;
    }();
    static_assert(NumberAccess::raw(Crc32c::of(blocks)) == bitwise_crc(blocks));
}

TEST(Crc32c, MatchesIndependentOracleAtEveryAlignmentAndTail) {
    Bytes bytes(16 + 257);
    std::uint32_t seed = 0x319e71a5U;
    for (auto &byte : bytes) {
        seed = seed * 1664525U + 1013904223U;
        byte = static_cast<std::uint8_t>(seed >> 24);
    }
    for (std::size_t alignment = 0; alignment < 16; ++alignment) {
        for (std::size_t size = 0; size <= 257; ++size) {
            const auto input = ByteView(bytes).subspan(alignment, size);
            ASSERT_EQ(crc_of(input), bitwise_crc(input)) << alignment << "," << size;
        }
    }
}

TEST(Crc32c, LongIncrementalInputsMatchIndependentOracle) {
    const Bytes bytes = counting(65553, 7, 13);
    const auto input = ByteView(bytes).subspan(1);
    const auto expected = bitwise_crc(input);
    ASSERT_EQ(crc_of(input), expected);
    for (std::size_t chunk = 1; chunk <= 31; ++chunk) {
        Crc32c crc;
        for (std::size_t offset = 0; offset < input.size();) {
            const auto remaining = input.size() - offset;
            const auto size = remaining < chunk ? remaining : chunk;
            crc.add(input.subspan(offset, size));
            crc.add(ByteView());
            offset += size;
        }
        ASSERT_EQ(NumberAccess::raw(crc.value()), expected) << chunk;
    }
}

// Lengths around each change of lanes, at several alignments, through the
// path this process selected: the instructions where the processor has them.
TEST(Crc32c, LaneBoundariesMatchIndependentOracle) {
    const auto lengths = lengths_around_lane_groups();
    const Bytes bytes = scrambled(lengths.back() + 7);
    for (const std::size_t alignment : {0U, 1U, 3U, 7U}) {
        for (const std::size_t length : lengths) {
            const auto input = ByteView(bytes).subspan(alignment, length);
            ASSERT_EQ(crc_of(input), bitwise_crc(input)) << alignment << "," << length;
        }
    }
}

TEST(Crc32c, LargeIncrementalChunksMatchOneCall) {
    const Bytes bytes = scrambled(3 * long_group + 11);
    const std::uint32_t expected = bitwise_crc(bytes);
    ASSERT_EQ(crc_of(bytes), expected);
    for (const std::size_t chunk :
         {short_group - 1, short_group, short_group + 1, short_group + 8, long_group - 1,
          long_group, long_group + 1, long_group + short_group + 3}) {
        Crc32c crc;
        for (std::size_t offset = 0; offset < bytes.size();) {
            const auto size = std::min(chunk, bytes.size() - offset);
            crc.add(ByteView(bytes).subspan(offset, size));
            offset += size;
        }
        ASSERT_EQ(NumberAccess::raw(crc.value()), expected) << chunk;
    }
}

// A zero run advances any register as that many zero bytes do.
TEST(Crc32c, ZeroRunsAdvanceAsZeroBytesDo) {
    for (const detail::Crc32cZeroRun *const run :
         {&detail::crc32c_long_lane, &detail::crc32c_short_lane}) {
        const Bytes zeros(run->bytes(), 0);
        for (unsigned bit = 0; bit < 32; ++bit) {
            const std::uint32_t state = std::uint32_t{1} << bit;
            ASSERT_EQ(run->advance(state), detail::crc32c_software_update(state, zeros))
                << run->bytes() << "," << bit;
        }
        for (const std::uint32_t state : starting_registers) {
            ASSERT_EQ(run->advance(state), detail::crc32c_software_update(state, zeros))
                << run->bytes() << "," << state;
        }
    }
    constexpr detail::Crc32cZeroRun none{0};
    static_assert(none.advance(0x319e71a5U) == 0x319e71a5U);
    constexpr detail::Crc32cZeroRun odd{11};
    static_assert(odd.advance(0x319e71a5U) ==
                  detail::crc32c_software_update(0x319e71a5U, std::array<std::uint8_t, 11>{}));
}

// The instructions give the software's register from any register, for each
// of the serial, lane and whole updates.
TEST(Crc32c, InstructionsMatchSoftwareFromAnyRegister) {
    EXPECT_EQ(detail::crc32c_hardware_selected(), detail::crc32c_hardware_present());
    if (!detail::crc32c_hardware_present()) {
        GTEST_SKIP() << "this build or processor uses no CRC-32C instructions";
    }
    const auto lengths = lengths_around_lane_groups();
    const Bytes bytes = scrambled(lengths.back() + 7);
    for (const std::uint32_t state : starting_registers) {
        for (const std::size_t alignment : {0U, 5U}) {
            for (std::size_t length = 0; length <= 40; ++length) {
                const auto input = ByteView(bytes).subspan(alignment, length);
                ASSERT_EQ(detail::crc32c_hardware_serial(state, input),
                          detail::crc32c_software_update(state, input))
                    << state << "," << alignment << "," << length;
            }
            for (const std::size_t length : lengths) {
                const auto input = ByteView(bytes).subspan(alignment, length);
                ASSERT_EQ(detail::crc32c_hardware_update(state, input),
                          detail::crc32c_software_update(state, input))
                    << state << "," << alignment << "," << length;
            }
            for (const std::size_t lane : {std::size_t{8}, detail::crc32c_short_lane.bytes(),
                                           detail::crc32c_long_lane.bytes()}) {
                const auto input = ByteView(bytes).subspan(alignment, 3 * lane);
                const detail::Crc32cLanes lanes = detail::crc32c_hardware_lanes(state, input);
                EXPECT_EQ(lanes.first, detail::crc32c_software_update(state, input.first(lane)));
                EXPECT_EQ(lanes.second, detail::crc32c_software_update(detail::crc32c_lane_start,
                                                                       input.subspan(lane, lane)));
                EXPECT_EQ(lanes.third, detail::crc32c_software_update(detail::crc32c_lane_start,
                                                                      input.subspan(2 * lane)));
            }
        }
    }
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
