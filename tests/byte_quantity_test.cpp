// Byte counts, offsets and alignments (BASE-13, BASE-14, BASE-15, BASE-17,
// BASE-18), at the largest values of a 64-bit and of an 8-bit representation.
#include <cstdint>
#include <functional>
#include <limits>

#include <gtest/gtest.h>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/error.h"
#include "gyldan/base/number.h"

namespace {

using gyldan::base::Alignment;
using gyldan::base::ArgumentFault;
using gyldan::base::BasicAlignment;
using gyldan::base::BasicByteCount;
using gyldan::base::BasicByteOffset;
using gyldan::base::ByteCount;
using gyldan::base::ByteOffset;
using gyldan::base::InvalidArgument;
using gyldan::base::NumberAccess;

using NarrowCount = BasicByteCount<std::uint8_t>;
using NarrowOffset = BasicByteOffset<std::uint8_t>;
using NarrowAlignment = BasicAlignment<std::uint8_t>;

constexpr std::uint64_t largest = std::numeric_limits<std::uint64_t>::max();

void expect_refused(const std::function<void()> &action, ArgumentFault reason) {
    try {
        action();
        ADD_FAILURE() << "not refused";
    } catch (const InvalidArgument &error) {
        EXPECT_EQ(error.reason(), reason);
    }
}

struct alignas(16) Sixteen {
    char bytes[48];
};

TEST(ByteCount, NamedConstruction) {
    EXPECT_EQ(NumberAccess::raw(ByteCount::bytes(123)), 123U);
    EXPECT_EQ(ByteCount::zero(), ByteCount::bytes(0));
    EXPECT_TRUE(ByteCount::zero().is_zero());
    EXPECT_FALSE(ByteCount::bytes(1).is_zero());
    EXPECT_EQ(ByteCount::of<Sixteen>(), ByteCount::bytes(48));
    EXPECT_EQ(ByteCount::of<std::uint32_t>(), ByteCount::bytes(4));
    EXPECT_EQ(ByteCount::kibibytes(3), ByteCount::bytes(3 * 1024));
    EXPECT_EQ(ByteCount::mebibytes(5), ByteCount::bytes(5 * 1024 * 1024));
    EXPECT_EQ(ByteCount::kibibytes(0), ByteCount::zero());
    static_assert(ByteCount::bytes(2) + ByteCount::bytes(3) == ByteCount::bytes(5));
}

TEST(ByteCount, NoCountIsAMultipleOfZero) {
    EXPECT_FALSE(ByteCount::bytes(8).is_multiple_of(ByteCount::zero()));
    EXPECT_FALSE(ByteCount::zero().is_multiple_of(ByteCount::zero()));
    EXPECT_TRUE(ByteCount::zero().is_multiple_of(ByteCount::bytes(8)));
    EXPECT_TRUE(ByteCount::bytes(24).is_multiple_of(ByteCount::bytes(8)));
    EXPECT_FALSE(ByteCount::bytes(20).is_multiple_of(ByteCount::bytes(8)));
    // Answered at compile time too, which a division by zero could not be.
    static_assert(!ByteCount::bytes(1).is_multiple_of(ByteCount::zero()));
    static_assert(!NarrowCount::bytes(255).is_multiple_of(NarrowCount::zero()));
}

TEST(ByteCount, SumsThatDoNotFitAreRefused) {
    EXPECT_EQ(ByteCount::bytes(largest - 1) + ByteCount::bytes(1), ByteCount::bytes(largest));
    expect_refused([] { (void)(ByteCount::bytes(largest) + ByteCount::bytes(1)); },
                   ArgumentFault::result_does_not_fit);
    expect_refused(
        [] { (void)(ByteCount::bytes(largest / 2 + 1) + ByteCount::bytes(largest / 2 + 1)); },
        ArgumentFault::result_does_not_fit);
    EXPECT_EQ(NarrowCount::bytes(200) + NarrowCount::bytes(55), NarrowCount::bytes(255));
    expect_refused([] { (void)(NarrowCount::bytes(200) + NarrowCount::bytes(56)); },
                   ArgumentFault::result_does_not_fit);
}

TEST(ByteCount, KibibytesAndMebibytesThatDoNotFitAreRefused) {
    EXPECT_EQ(ByteCount::kibibytes(largest >> 10), ByteCount::bytes((largest >> 10) << 10));
    expect_refused([] { (void)ByteCount::kibibytes((largest >> 10) + 1); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(ByteCount::mebibytes(largest >> 20), ByteCount::bytes((largest >> 20) << 20));
    expect_refused([] { (void)ByteCount::mebibytes((largest >> 20) + 1); },
                   ArgumentFault::result_does_not_fit);
    // An 8-bit count holds no whole kibibyte; zero still fits.
    EXPECT_EQ(NarrowCount::kibibytes(0), NarrowCount::zero());
    expect_refused([] { (void)NarrowCount::kibibytes(1); }, ArgumentFault::result_does_not_fit);
    expect_refused([] { (void)NarrowCount::mebibytes(1); }, ArgumentFault::result_does_not_fit);
}

TEST(ByteOffset, NamedConstructionAndDistance) {
    EXPECT_EQ(NumberAccess::raw(ByteOffset::at(40)), 40U);
    EXPECT_EQ(ByteOffset::zero(), ByteOffset::at(0));
    EXPECT_EQ(ByteOffset::at(10) + ByteCount::bytes(5), ByteOffset::at(15));
    EXPECT_EQ(distance(ByteOffset::at(10), ByteOffset::at(15)), ByteCount::bytes(5));
    EXPECT_EQ(distance(ByteOffset::at(10), ByteOffset::at(10)), ByteCount::zero());
    expect_refused([] { (void)distance(ByteOffset::at(11), ByteOffset::at(10)); },
                   ArgumentFault::distance_runs_downwards);
    EXPECT_EQ(distance(ByteOffset::zero(), ByteOffset::at(largest)), ByteCount::bytes(largest));
}

TEST(ByteOffset, OffsetsThatDoNotFitAreRefused) {
    EXPECT_EQ(ByteOffset::at(largest - 3) + ByteCount::bytes(3), ByteOffset::at(largest));
    expect_refused([] { (void)(ByteOffset::at(largest - 3) + ByteCount::bytes(4)); },
                   ArgumentFault::result_does_not_fit);
    expect_refused([] { (void)(NarrowOffset::at(250) + NarrowCount::bytes(6)); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(NarrowOffset::at(250) + NarrowCount::bytes(5), NarrowOffset::at(255));
}

TEST(ByteOffset, Alignment) {
    const Alignment eight = Alignment::bytes(8);
    EXPECT_TRUE(ByteOffset::at(16).is_aligned(eight));
    EXPECT_FALSE(ByteOffset::at(17).is_aligned(eight));
    EXPECT_TRUE(ByteOffset::zero().is_aligned(Alignment::bytes(4096)));
    EXPECT_EQ(ByteOffset::at(17).aligned_up(eight), ByteOffset::at(24));
    EXPECT_EQ(ByteOffset::at(24).aligned_up(eight), ByteOffset::at(24));
    EXPECT_EQ(ByteOffset::at(1).aligned_up(Alignment::bytes(1)), ByteOffset::at(1));
    // The largest aligned offset is reachable; one past it is refused, not wrapped.
    EXPECT_EQ(ByteOffset::at(largest - 7).aligned_up(eight), ByteOffset::at(largest - 7));
    EXPECT_EQ(ByteOffset::at(largest - 14).aligned_up(eight), ByteOffset::at(largest - 7));
    expect_refused([] { (void)ByteOffset::at(largest - 6).aligned_up(Alignment::bytes(8)); },
                   ArgumentFault::result_does_not_fit);
    expect_refused([] { (void)ByteOffset::at(largest).aligned_up(Alignment::bytes(2)); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(ByteOffset::at(largest).aligned_up(Alignment::bytes(1)), ByteOffset::at(largest));
    // Narrow: 8-bit offsets reach 255; the largest offset aligned to 4 is 252.
    EXPECT_EQ(NarrowOffset::at(250).aligned_up(NarrowAlignment::bytes(4)), NarrowOffset::at(252));
    expect_refused([] { (void)NarrowOffset::at(253).aligned_up(NarrowAlignment::bytes(4)); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(NarrowOffset::at(1).aligned_up(NarrowAlignment::bytes(128)), NarrowOffset::at(128));
    expect_refused([] { (void)NarrowOffset::at(129).aligned_up(NarrowAlignment::bytes(128)); },
                   ArgumentFault::result_does_not_fit);
}

TEST(Alignment, PowersOfTwoOnly) {
    EXPECT_EQ(Alignment::word(), Alignment::bytes(8));
    EXPECT_EQ(Alignment::of<std::uint32_t>(), Alignment::bytes(alignof(std::uint32_t)));
    EXPECT_EQ(Alignment::of<Sixteen>(), Alignment::bytes(16));
    EXPECT_EQ(stricter(Alignment::bytes(4), Alignment::bytes(16)), Alignment::bytes(16));
    EXPECT_EQ(stricter(Alignment::bytes(16), Alignment::bytes(4)), Alignment::bytes(16));
    EXPECT_EQ(Alignment::bytes(std::uint64_t{1} << 63), Alignment::bytes(std::uint64_t{1} << 63));
    for (const std::uint64_t bad :
         {std::uint64_t{0}, std::uint64_t{3}, std::uint64_t{6}, std::uint64_t{12}, largest}) {
        SCOPED_TRACE(bad);
        expect_refused([bad] { (void)Alignment::bytes(bad); },
                       ArgumentFault::alignment_not_power_of_two);
    }
    EXPECT_EQ(NarrowAlignment::bytes(128), NarrowAlignment::bytes(128));
    expect_refused([] { (void)NarrowAlignment::bytes(255); },
                   ArgumentFault::alignment_not_power_of_two);
}

TEST(ByteQuantities, FailedOperationsLeaveOperandsUnchanged) {
    const ByteCount count = ByteCount::bytes(largest);
    const ByteOffset offset = ByteOffset::at(largest);
    expect_refused([&] { (void)(count + ByteCount::bytes(1)); },
                   ArgumentFault::result_does_not_fit);
    expect_refused([&] { (void)(offset + ByteCount::bytes(1)); },
                   ArgumentFault::result_does_not_fit);
    EXPECT_EQ(count, ByteCount::bytes(largest));
    EXPECT_EQ(offset, ByteOffset::at(largest));
}

} // namespace
