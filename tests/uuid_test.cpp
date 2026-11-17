// The UUID type (BASE-20, BASE-21, BASE-25, BASE-26).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/base/error.h"
#include "gyldan/base/uuid.h"

namespace {

using gyldan::base::ArgumentFault;
using gyldan::base::InvalidArgument;
using gyldan::base::Uuid;

// The version 1 example of RFC 9562, appendix A.1: a UUID of a version other
// than 4, fixed in code.
constexpr std::string_view rfc_v1_text = "c232ab00-9414-11ec-b3c8-9f6bdeced846";
constexpr Uuid::Bytes rfc_v1_bytes{0xc2, 0x32, 0xab, 0x00, 0x94, 0x14, 0x11, 0xec,
                                   0xb3, 0xc8, 0x9f, 0x6b, 0xde, 0xce, 0xd8, 0x46};

// BASE-26: made at compile time, from bytes and from text.
constexpr Uuid compile_time_from_text = Uuid::parse(rfc_v1_text);
constexpr Uuid compile_time_from_bytes = Uuid::from_bytes(rfc_v1_bytes);
static_assert(compile_time_from_text == compile_time_from_bytes);
static_assert(!compile_time_from_text.is_nil());
static_assert(Uuid().is_nil());
static_assert(Uuid::parse("00000000-0000-0000-0000-000000000000").is_nil());

// BASE-25: plain data of exactly 16 bytes, byte alignment, no padding.
static_assert(sizeof(Uuid) == 16);
static_assert(alignof(Uuid) == 1);
static_assert(std::is_trivially_copyable_v<Uuid>);
static_assert(std::is_standard_layout_v<Uuid>);
static_assert(std::has_unique_object_representations_v<Uuid>);

TEST(Uuid, CompileTimeEqualsRunTime) {
    const std::string text(rfc_v1_text);
    EXPECT_EQ(Uuid::parse(text), compile_time_from_text);
    EXPECT_EQ(Uuid::from_bytes(rfc_v1_bytes), compile_time_from_bytes);
    EXPECT_EQ(compile_time_from_text.bytes(), rfc_v1_bytes);
    EXPECT_EQ(compile_time_from_text.text(), rfc_v1_text);
}

TEST(Uuid, TextOutAndInForRandomValues) {
    std::mt19937_64 random(0x75756964);
    std::uniform_int_distribution<int> byte(0, 255);
    for (int count = 0; count < 2000; ++count) {
        Uuid::Bytes bytes{};
        for (auto &b : bytes) {
            b = static_cast<std::uint8_t>(byte(random));
        }
        const Uuid uuid = Uuid::from_bytes(bytes);
        const std::string text = uuid.text();
        ASSERT_EQ(text.size(), 36U);
        ASSERT_EQ(Uuid::parse(text), uuid) << text;
        ASSERT_EQ(Uuid::parse(text).bytes(), bytes);
    }
}

TEST(Uuid, EitherCaseInLowercaseOut) {
    for (const std::string_view text :
         {"C232AB00-9414-11EC-B3C8-9F6BDECED846", "c232AB00-9414-11eC-b3C8-9f6BdEcEd846"}) {
        SCOPED_TRACE(text);
        EXPECT_EQ(Uuid::parse(text), compile_time_from_text);
        EXPECT_EQ(Uuid::parse(text).text(), rfc_v1_text);
    }
    EXPECT_EQ(Uuid::from_bytes(Uuid::Bytes{0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                                           0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff})
                  .text(),
              "ffffffff-ffff-ffff-ffff-ffffffffffff");
    EXPECT_EQ(Uuid().text(), "00000000-0000-0000-0000-000000000000");
}

TEST(Uuid, EveryMalformedTextIsRefused) {
    using namespace std::string_view_literals;
    const std::string valid(rfc_v1_text);
    std::vector<std::string> malformed = {
        "",
        valid.substr(1),                              // one short
        valid + "0",                                  // one long
        "{" + valid + "}",                            // braces
        "urn:uuid:" + valid,                          // a URN prefix
        " " + valid.substr(1),                        // a leading space
        valid.substr(0, 35) + " ",                    // a trailing space
        "c232ab0009414-11ec-b3c8-9f6bdeced846",       // a dash missing, digits in its place
        "c232ab00-941411ec-b3c8-9f6bdeced846-",       // a dash out of place
        "c232ab-00-9414-11ec-b3c89f6bdeced846",       // dashes moved
        "c232ab00-9414-11ec-b3c8-9f6bdeced84g",       // a letter beyond f
        "c232ab00-9414-11ec-b3c8-9f6bdeced84G",       // in uppercase too
        "c232ab00_9414_11ec_b3c8_9f6bdeced846",       // other separators
        "c232ab009414111ecb3c89f6bdeced846000",       // no dashes at all, right length
        "c232ab00-9414-11ec-b3c8-9f6bdeced8\xc3\xa9", // non-ASCII
        std::string("c232ab00-9414-11ec-b3c8-9f6bdeced8\0"
                    "6",
                    36), // NUL
        "------------------------------------",
    };
    for (std::size_t position = 0; position < valid.size(); ++position) {
        std::string changed = valid;
        changed[position] = changed[position] == '-' ? 'a' : '-';
        malformed.push_back(changed); // every position's character swapped for the wrong kind
    }
    for (const std::string &text : malformed) {
        SCOPED_TRACE(text);
        try {
            (void)Uuid::parse(text);
            ADD_FAILURE() << "accepted";
        } catch (const InvalidArgument &error) {
            EXPECT_EQ(error.reason(), ArgumentFault::not_uuid_text);
        }
    }
}

TEST(Uuid, OrderAndHashAgreeWithTheBytes) {
    std::mt19937_64 random(0x6f72646572);
    std::uniform_int_distribution<int> byte(0, 255);
    std::vector<Uuid> uuids;
    for (int count = 0; count < 300; ++count) {
        Uuid::Bytes bytes{};
        for (auto &b : bytes) {
            b = static_cast<std::uint8_t>(byte(random) % 4); // small alphabet, so prefixes collide
        }
        uuids.push_back(Uuid::from_bytes(bytes));
    }
    const std::hash<Uuid> hash;
    for (const Uuid &left : uuids) {
        for (const Uuid &right : uuids) {
            ASSERT_EQ(left <=> right, left.bytes() <=> right.bytes());
            ASSERT_EQ(left == right, left.bytes() == right.bytes());
            if (left == right) {
                ASSERT_EQ(hash(left), hash(right));
            }
        }
    }
    std::unordered_set<Uuid> set(uuids.begin(), uuids.end());
    for (const Uuid &uuid : uuids) {
        EXPECT_EQ(set.count(uuid), 1U);
    }
}

} // namespace
