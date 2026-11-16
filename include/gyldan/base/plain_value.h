// What may be placed in store memory as a plain value (BASE-50). This is the
// only place the rule is written (BASE-51).
#pragma once

#include <cstddef>
#include <type_traits>

namespace gyldan::base {

// The strictest alignment store memory gives an object: a word of eight
// bytes, on every target.
inline constexpr std::size_t word_alignment = 8;

// Trivially copyable and standard layout, needing no stricter alignment than
// a word. A structure that holds a stored reference instead of a plain value
// uses gyldan-store's definition of that reference, not this (BASE-51).
template<class T>
concept PlainValue =
    std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T> && alignof(T) <= word_alignment;

}  // namespace gyldan::base
