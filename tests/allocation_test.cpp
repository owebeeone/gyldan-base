// Successful operations allocate nothing and build no message (BASE-62 and the
// design's success-path cost rules). This file replaces the global allocation
// functions of the test program with ones that count.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <string_view>

#include <gtest/gtest.h>

#include "gyldan/base/byte_codec.h"
#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/bytes.h"
#include "gyldan/base/crc32c.h"
#include "gyldan/base/fixed.h"
#include "gyldan/base/sha256.h"
#include "gyldan/base/uuid.h"
#include "gyldan/base/uuid_source.h"

namespace {

thread_local std::size_t allocations = 0;

void *counted_allocation(std::size_t size) {
    ++allocations;
    void *block = std::malloc(size == 0 ? 1 : size);
    if (block == nullptr) {
        throw std::bad_alloc();
    }
    return block;
}

} // namespace

// The whole unaligned family is replaced, nothrow forms included, so that
// every unaligned allocation and deallocation goes through malloc and free.
// Replacing only some would mix this program's allocator with a sanitizer's.
// The aligned forms are left to the implementation, which pairs them itself.
void *operator new(std::size_t size) {
    return counted_allocation(size);
}

void *operator new[](std::size_t size) {
    return counted_allocation(size);
}

void *operator new(std::size_t size, const std::nothrow_t &) noexcept {
    ++allocations;
    return std::malloc(size == 0 ? 1 : size);
}

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept {
    ++allocations;
    return std::malloc(size == 0 ? 1 : size);
}

void operator delete(void *block) noexcept {
    std::free(block);
}

void operator delete[](void *block) noexcept {
    std::free(block);
}

void operator delete(void *block, std::size_t) noexcept {
    std::free(block);
}

void operator delete[](void *block, std::size_t) noexcept {
    std::free(block);
}

void operator delete(void *block, const std::nothrow_t &) noexcept {
    std::free(block);
}

void operator delete[](void *block, const std::nothrow_t &) noexcept {
    std::free(block);
}

namespace {

namespace base = gyldan::base;

// Counts the allocations `action` makes on this thread.
template <class Action> std::size_t allocations_during(Action &&action) {
    const std::size_t before = allocations;
    action();
    return allocations - before;
}

TEST(SuccessPath, CountingWorks) {
    EXPECT_GT(allocations_during([] {
                  int *volatile block = new int(1);
                  delete block;
              }),
              0U);
}

TEST(SuccessPath, ByteQuantitiesAllocateNothing) {
    EXPECT_EQ(allocations_during([] {
                  const auto count = base::ByteCount::bytes(10) + base::ByteCount::kibibytes(4);
                  const auto offset =
                      (base::ByteOffset::at(3) + count).aligned_up(base::Alignment::bytes(64));
                  volatile bool aligned = offset.is_aligned(base::Alignment::word());
                  volatile bool multiple = count.is_multiple_of(base::ByteCount::bytes(2));
                  (void)distance(base::ByteOffset::zero(), offset);
                  (void)aligned;
                  (void)multiple;
              }),
              0U);
}

TEST(SuccessPath, UuidParseCompareHashAndCountingAllocateNothing) {
    EXPECT_EQ(allocations_during([] {
                  const base::Uuid a = base::Uuid::parse("C232AB00-9414-11EC-B3C8-9F6BDECED846");
                  base::CountingUuidSource source;
                  const base::Uuid b = source.next();
                  volatile bool less = a < b;
                  volatile std::size_t hash = std::hash<base::Uuid>{}(a);
                  (void)less;
                  (void)hash;
              }),
              0U);
}

TEST(SuccessPath, CodecReadsAndChecksumsAllocateNothing) {
    const base::Bytes bytes(64, 0x5a);
    EXPECT_EQ(allocations_during([&] {
                  volatile std::uint64_t value =
                      base::read<base::WireU64>(bytes, base::ByteOffset::at(3));
                  volatile std::int16_t small =
                      base::read<base::WireI16>(bytes, base::ByteOffset::at(60));
                  const base::Uuid uuid = base::read_uuid(bytes, base::ByteOffset::at(10));
                  base::Crc32c crc;
                  crc.add(bytes);
                  base::Sha256 sha;
                  sha.add(bytes);
                  volatile std::uint8_t first = sha.finish()[0];
                  (void)value;
                  (void)small;
                  (void)uuid;
                  (void)first;
                  (void)crc.value();
              }),
              0U);
}

TEST(SuccessPath, FixedNumbersAllocateNothing) {
    EXPECT_EQ(allocations_during([] {
                  base::FixedU64 value = std::uint64_t{41};
                  ++value;
                  value *= std::uint32_t{3};
                  volatile std::uint64_t result = value;
                  (void)result;
              }),
              0U);
}

TEST(SuccessPath, AMessageIsBuiltOnlyOnFailure) {
    // The same checks that refuse with a message build nothing when they
    // pass. (How a refusal stores its message is the standard library's
    // choice: MSVC copies it with malloc, libstdc++ with operator new.)
    EXPECT_EQ(allocations_during([] {
                  (void)base::Uuid::parse("00000000-0000-0000-0000-000000000000");
                  (void)base::Alignment::bytes(4096);
                  (void)(base::ByteCount::bytes(1) + base::ByteCount::bytes(2));
              }),
              0U);
}

} // namespace
