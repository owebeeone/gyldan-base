// The UUID source concept and the counting source (BASE-22, BASE-23).
#include <cstdint>
#include <set>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/base/error.h"
#include "gyldan/base/uuid.h"
#include "gyldan/base/uuid_source.h"

namespace {

using gyldan::base::ArgumentFault;
using gyldan::base::CountingUuidSource;
using gyldan::base::InvalidArgument;
using gyldan::base::Uuid;
using gyldan::base::UuidSource;

struct GivesUuids {
    Uuid next() {
        return Uuid();
    }
};

struct GivesBytes {
    Uuid::Bytes next() {
        return {};
    }
};

struct ConstOnly {
    Uuid next() const = delete;
};

static_assert(UuidSource<CountingUuidSource>);
static_assert(UuidSource<GivesUuids>);
static_assert(!UuidSource<GivesBytes>);
static_assert(!UuidSource<ConstOnly>);
static_assert(!UuidSource<int>);

bool is_version_four(const Uuid &uuid) {
    return (uuid.bytes()[6] & 0xf0) == 0x40 && (uuid.bytes()[8] & 0xc0) == 0x80;
}

TEST(CountingUuidSource, NeverNilAscendingUniqueVersionFour) {
    CountingUuidSource source;
    std::set<Uuid> seen;
    Uuid previous;
    for (int count = 0; count < 100000; ++count) {
        const Uuid uuid = source.next();
        ASSERT_FALSE(uuid.is_nil());
        ASSERT_TRUE(is_version_four(uuid)) << uuid.text();
        ASSERT_LT(previous, uuid) << uuid.text();
        ASSERT_TRUE(seen.insert(uuid).second) << uuid.text();
        previous = uuid;
    }
}

TEST(CountingUuidSource, FirstValues) {
    CountingUuidSource source;
    EXPECT_EQ(source.next().text(), "00000000-0000-4000-8000-000000000000");
    EXPECT_EQ(source.next().text(), "00000000-0000-4000-8000-000000000001");
    EXPECT_EQ(source.next().text(), "00000000-0000-4000-8000-000000000002");
}

TEST(CountingUuidSource, TwoNewSourcesGiveTheSameSequence) {
    CountingUuidSource first;
    CountingUuidSource second;
    for (int count = 0; count < 1000; ++count) {
        ASSERT_EQ(first.next(), second.next());
    }
}

TEST(CountingUuidSource, CarriesAcrossTheFixedBits) {
    // Across the variant bits of byte 8 into byte 7.
    CountingUuidSource variant =
        CountingUuidSource::continuing_after(Uuid::parse("00000000-0000-4000-bfff-ffffffffffff"));
    EXPECT_EQ(variant.next().text(), "00000000-0000-4001-8000-000000000000");
    // Across the version nibble of byte 6 into byte 5.
    CountingUuidSource version =
        CountingUuidSource::continuing_after(Uuid::parse("00000000-0000-4fff-bfff-ffffffffffff"));
    EXPECT_EQ(version.next().text(), "00000000-0001-4000-8000-000000000000");
    // Across the boundary between the two 64-bit words of the count: payload
    // 2^64 - 1 sets the low two bits of byte 7; 2^64 is the next bit up.
    CountingUuidSource words =
        CountingUuidSource::continuing_after(Uuid::parse("00000000-0000-4003-bfff-ffffffffffff"));
    const Uuid a = words.next();
    const Uuid b = words.next();
    EXPECT_EQ(a.text(), "00000000-0000-4004-8000-000000000000");
    EXPECT_EQ(b.text(), "00000000-0000-4004-8000-000000000001");
    EXPECT_LT(a, b);
}

TEST(CountingUuidSource, ExhaustionIsRefusedNotWrapped) {
    CountingUuidSource source =
        CountingUuidSource::continuing_after(Uuid::parse("ffffffff-ffff-4fff-bfff-fffffffffffe"));
    EXPECT_EQ(source.next().text(), "ffffffff-ffff-4fff-bfff-ffffffffffff");
    for (int attempt = 0; attempt < 2; ++attempt) {
        try {
            (void)source.next();
            ADD_FAILURE() << "a UUID after the last";
        } catch (const InvalidArgument &error) {
            EXPECT_EQ(error.reason(), ArgumentFault::result_does_not_fit);
        }
    }
    CountingUuidSource after_last =
        CountingUuidSource::continuing_after(Uuid::parse("ffffffff-ffff-4fff-bfff-ffffffffffff"));
    EXPECT_THROW((void)after_last.next(), InvalidArgument);
}

} // namespace
