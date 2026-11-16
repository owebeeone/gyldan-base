// The fixed-width integer types gyldan stores, named by width (BASE-42), and
// the rule for converting into them without loss (BASE-43).
//
// A width is named by a tag, not by an integer type: `std::uint64_t` is only
// another name for a platform type such as `unsigned long`, so a template over
// integer types could not tell `Fixed<long>` from `Fixed<std::int64_t>`. With
// tags, a platform-sized type is refused on every platform.
#pragma once

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "gyldan/base/detail/integer.h"

namespace gyldan::base {

struct WireU8 {
    using type = std::uint8_t;
};
struct WireU16 {
    using type = std::uint16_t;
};
struct WireU32 {
    using type = std::uint32_t;
};
struct WireU64 {
    using type = std::uint64_t;
};
struct WireI8 {
    using type = std::int8_t;
};
struct WireI16 {
    using type = std::int16_t;
};
struct WireI32 {
    using type = std::int32_t;
};
struct WireI64 {
    using type = std::int64_t;
};

// Exactly the eight width tags.
template<class Tag>
concept WireTag = std::same_as<Tag, WireU8> || std::same_as<Tag, WireU16> || std::same_as<Tag, WireU32> ||
                  std::same_as<Tag, WireU64> || std::same_as<Tag, WireI8> || std::same_as<Tag, WireI16> ||
                  std::same_as<Tag, WireI32> || std::same_as<Tag, WireI64>;

// Every value of From is a value of To, judged by type alone (BASE-43).
// Refused: bool; a character type; a signed type into an unsigned one; an
// unsigned type into a signed one that is not strictly wider; any type into a
// narrower one. A literal is judged by its type, so an unsigned number takes
// an unsigned literal.
template<class From, class To>
concept Lossless = detail::NumericInteger<From> && detail::NumericInteger<To> &&
                   (!std::is_signed_v<From> || std::is_signed_v<To>) &&
                   std::numeric_limits<From>::digits <= std::numeric_limits<To>::digits;

}  // namespace gyldan::base
