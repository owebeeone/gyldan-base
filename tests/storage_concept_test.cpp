// What may be placed in store memory (BASE-50), as compile-time checks.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "gyldan/base/fixed.h"
#include "gyldan/base/plain_value.h"
#include "gyldan/base/store_object.h"
#include "gyldan/base/uuid.h"

namespace {

namespace base = gyldan::base;
using base::PlainValue;
using base::StoreObject;

struct Point {
    std::int32_t x;
    std::int32_t y;
};

struct alignas(8) WordAligned {
    std::uint64_t value;
};

struct alignas(16) OverAligned {
    std::uint64_t value[2];
};

struct WithString {
    std::string text;
};

struct NonTrivialCopy {
    NonTrivialCopy() = default;

    NonTrivialCopy(const NonTrivialCopy &) {}

    std::uint64_t value = 0;
};

struct NotStandardLayout {
    std::uint32_t a;

    std::uint32_t second() const {
        return b;
    }

  private:
    std::uint32_t b = 0;

  public:
    std::uint32_t c;
};

struct NonTrivialDestructor {
    ~NonTrivialDestructor() {}
};

// A stored record that cannot be copied, like one holding a stored reference
// whose copy is deleted: trivial destruction does not need a copy.
struct StoredReferenceLike {
    StoredReferenceLike() = default;
    StoredReferenceLike(const StoredReferenceLike &) = delete;
    StoredReferenceLike &operator=(const StoredReferenceLike &) = delete;
    base::FixedU64 word;
};

struct Node {
    base::FixedU64 transaction;
    base::FixedU16 level;
    StoredReferenceLike children[4];
};

// A class that holds an address, marked by its owning repository.
struct RuntimeReference {
    const Node *target;
};

} // namespace

template <> struct gyldan::base::holds_no_address<RuntimeReference> : std::false_type {};

namespace {

// ---- PlainValue
static_assert(PlainValue<std::uint8_t> && PlainValue<std::int64_t> && PlainValue<double>);
static_assert(PlainValue<Point> && PlainValue<WordAligned> && PlainValue<base::Uuid> &&
              PlainValue<base::FixedU32>);
static_assert(PlainValue<std::array<std::uint16_t, 5>>);
static_assert(!PlainValue<OverAligned>); // stricter than a word
static_assert(!PlainValue<WithString>);
static_assert(!PlainValue<NonTrivialCopy>);
static_assert(!PlainValue<NotStandardLayout>);
static_assert(!PlainValue<int &>);
static_assert(!PlainValue<void>);

// ---- StoreObject
static_assert(StoreObject<Point> && StoreObject<base::Uuid> && StoreObject<base::FixedU64>);
static_assert(StoreObject<StoredReferenceLike> && StoreObject<Node>); // noncopyable is fine
static_assert(StoreObject<OverAligned>); // the object rule says nothing of alignment
static_assert(StoreObject<std::uint8_t[64]>);
static_assert(!StoreObject<NonTrivialDestructor>);
static_assert(!StoreObject<NotStandardLayout>);
static_assert(!StoreObject<WithString>);
static_assert(!StoreObject<std::vector<int>>);
static_assert(!StoreObject<std::unique_ptr<int>>);
// Types that hold an address.
static_assert(!StoreObject<int *> && !StoreObject<const Node *> && !StoreObject<void *>);
static_assert(!StoreObject<int Point::*>);
static_assert(!StoreObject<std::nullptr_t>);
static_assert(!StoreObject<int &>);
static_assert(!StoreObject<Node *[3]>);
static_assert(!StoreObject<const int *const>);
static_assert(!StoreObject<std::span<const std::uint8_t>>);
static_assert(!StoreObject<std::string_view>);
static_assert(!StoreObject<std::reference_wrapper<Node>>);
static_assert(!StoreObject<RuntimeReference>); // marked by its owner
static_assert(!StoreObject<RuntimeReference[2]>);

TEST(StorageConcepts, CheckedAtCompileTime) {
    SUCCEED() << "the checks above are static assertions";
}

} // namespace
