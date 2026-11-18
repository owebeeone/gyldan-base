// Which built-in integer types count as numbers.
#pragma once

#include <concepts>
#include <type_traits>

namespace gyldan::base::detail {

// A character type is text, not a number, and the signedness of `char` and
// `wchar_t` differs between platforms. `signed char` and `unsigned char` are
// the 8-bit integers (std::int8_t and std::uint8_t), so they are numbers.
template <class T>
concept CharacterType =
    std::same_as<T, char> || std::same_as<T, wchar_t> || std::same_as<T, char8_t> ||
    std::same_as<T, char16_t> || std::same_as<T, char32_t>;

// An integer type that holds a number: not bool and not a character type.
template <class T>
concept NumericInteger = std::integral<T> && !std::same_as<std::remove_cv_t<T>, bool> &&
                         !CharacterType<std::remove_cv_t<T>>;

} // namespace gyldan::base::detail
