// What may be placed in store memory as an object (BASE-50). This is the only
// place the rule is written (BASE-51).
//
// A store object is standard layout and trivially destructible, and holds no
// address of its own or of anything else. C++ cannot list a class's members,
// so the address rule is checked structurally for the type itself: a pointer,
// a reference, a member pointer, std::nullptr_t, a view type that holds a
// pointer (std::span, std::basic_string_view, std::reference_wrapper), and an
// array of any of these are refused. For a class, holds_no_address is the
// point of customisation: a repository whose class holds an address (a
// runtime reference, say) specialises it to false for that class, so no
// structure can store one. That every member of a stored class is free of
// addresses remains its author's obligation.
#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>
#include <type_traits>

namespace gyldan::base {

template <class T> struct holds_no_address : std::true_type {};

template <class T> struct holds_no_address<T *> : std::false_type {};

template <class T> struct holds_no_address<T &> : std::false_type {};

template <class T> struct holds_no_address<T &&> : std::false_type {};

template <class T, class Class> struct holds_no_address<T Class::*> : std::false_type {};

template <> struct holds_no_address<std::nullptr_t> : std::false_type {};

template <class T, std::size_t Extent>
struct holds_no_address<std::span<T, Extent>> : std::false_type {};

template <class Char, class Traits>
struct holds_no_address<std::basic_string_view<Char, Traits>> : std::false_type {};

template <class T> struct holds_no_address<std::reference_wrapper<T>> : std::false_type {};

template <class T, std::size_t Count>
struct holds_no_address<T[Count]> : holds_no_address<std::remove_cv_t<T>> {};

template <class T> struct holds_no_address<T[]> : holds_no_address<std::remove_cv_t<T>> {};

template <class T>
inline constexpr bool holds_no_address_v = holds_no_address<std::remove_cv_t<T>>::value;

template <class T>
concept StoreObject =
    std::is_standard_layout_v<T> && std::is_trivially_destructible_v<T> && holds_no_address_v<T>;

} // namespace gyldan::base
