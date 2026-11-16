// The shared error and gyldan-base's refusals (BASE-60 to BASE-65).
#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

#include <gtest/gtest.h>

#include "gyldan/base/error.h"

namespace {

using gyldan::base::ArgumentFault;
using gyldan::base::Damage;
using gyldan::base::Damaged;
using gyldan::base::InvalidArgument;

constexpr std::array all_damage{Damage::cut_short,         Damage::unknown_kind,   Damage::invalid_value,
                                Damage::not_canonical,     Damage::checksum_mismatch, Damage::trailing_bytes,
                                Damage::inconsistent,      Damage::missing};
constexpr std::array all_faults{ArgumentFault::alignment_not_power_of_two, ArgumentFault::distance_runs_downwards,
                                ArgumentFault::result_does_not_fit, ArgumentFault::not_uuid_text,
                                ArgumentFault::read_past_end};

// One shared error, from the standard hierarchy; no common gyldan base class.
static_assert(std::is_base_of_v<std::runtime_error, Damaged>);
static_assert(std::is_base_of_v<std::invalid_argument, InvalidArgument>);
static_assert(!std::is_base_of_v<Damaged, InvalidArgument> && !std::is_base_of_v<InvalidArgument, Damaged>);
static_assert(noexcept(std::declval<const Damaged&>().reason()));

TEST(Damaged, EachReasonRaisedAndReadBackByName) {
    for (const Damage reason : all_damage) {
        try {
            throw Damaged(reason);
        } catch (const Damaged& error) {
            EXPECT_EQ(error.reason(), reason);
            EXPECT_NE(std::string_view(error.what()), "");
        }
    }
}

TEST(Damaged, ContextIsCopiedIntoTheMessage) {
    std::string context = "node at offset 4096";
    const Damaged error(Damage::unknown_kind, context);
    context.assign("changed after raising");
    EXPECT_EQ(error.reason(), Damage::unknown_kind);
    EXPECT_NE(std::string_view(error.what()).find("node at offset 4096"), std::string_view::npos);
}

TEST(Damaged, CaughtAsTheStandardBase) {
    try {
        throw Damaged(Damage::checksum_mismatch);
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(dynamic_cast<const Damaged&>(error).reason(), Damage::checksum_mismatch);
    }
}

TEST(InvalidArgument, EachReasonRaisedAndReadBackByName) {
    for (const ArgumentFault reason : all_faults) {
        try {
            throw InvalidArgument(reason);
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(dynamic_cast<const InvalidArgument&>(error).reason(), reason);
        }
    }
}

TEST(Damage, ReasonsNameNothingStored) {
    // BASE-65: no reason names what a repository stores. The names are the
    // byte-level vocabulary of BASE-63 and nothing else.
    for (const Damage reason : all_damage) {
        const std::string_view message = gyldan::base::detail::describe(reason);
        for (const std::string_view stored_thing : {"segment", "node", "tree", "journal", "header", "concept", "generation"}) {
            EXPECT_EQ(message.find(stored_thing), std::string_view::npos) << message;
        }
    }
}

}  // namespace
