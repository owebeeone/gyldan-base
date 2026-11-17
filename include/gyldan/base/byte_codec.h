// Reading and writing numbers and UUIDs at a position in a run of bytes, in
// the big-endian order of BASE-40 (BASE-32).
//
// The whole range is checked before any byte is touched. A read past the end
// throws InvalidArgument, read_past_end; it is never undefined. A decoder
// that reads its own stored format may report that as Damaged, cut_short, at
// its own boundary. The bytes are assembled explicitly, so a position need
// not be aligned and the host's byte order changes nothing.
#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

#include "gyldan/base/byte_quantity.h"
#include "gyldan/base/bytes.h"
#include "gyldan/base/error.h"
#include "gyldan/base/number.h"
#include "gyldan/base/uuid.h"
#include "gyldan/base/wire.h"

namespace gyldan::base {

namespace detail {

inline constexpr unsigned codec_byte_bits = 8;

// The index of the first of `width` bytes at `at` in a view of `size` bytes.
// Throws InvalidArgument, read_past_end, unless all of them are inside.
inline std::size_t checked_start(std::size_t size, ByteOffset at, std::size_t width) {
    const std::uint64_t start = NumberAccess::raw(at);
    const auto length = static_cast<std::uint64_t>(size);
    if (start > length || static_cast<std::uint64_t>(width) > length - start) {
        throw InvalidArgument(ArgumentFault::read_past_end);
    }
    return static_cast<std::size_t>(start);
}

// The index of the first of `width` bytes at `at` in `to`, after growing `to`
// with zero bytes to hold them. Throws InvalidArgument, result_does_not_fit,
// when the end does not fit; if growing fails, `to` is unchanged.
inline std::size_t prepared_start(Bytes &to, ByteOffset at, std::size_t width) {
    const std::uint64_t start = NumberAccess::raw(at);
    const auto limit = static_cast<std::uint64_t>(to.max_size());
    if (start > limit || static_cast<std::uint64_t>(width) > limit - start) {
        throw InvalidArgument(ArgumentFault::result_does_not_fit);
    }
    const auto end = static_cast<std::size_t>(start + width);
    if (end > to.size()) {
        to.resize(end);
    }
    return static_cast<std::size_t>(start);
}

} // namespace detail

// The number of type Tag::type at `at`.
template <WireTag Tag> typename Tag::type read(ByteView from, ByteOffset at) {
    using Value = typename Tag::type;
    using Word = std::make_unsigned_t<Value>;
    const std::size_t start = detail::checked_start(from.size(), at, sizeof(Value));
    Word word{};
    for (std::size_t index = 0; index < sizeof(Value); ++index) {
        word = static_cast<Word>((static_cast<std::uint64_t>(word) << detail::codec_byte_bits) |
                                 from[start + index]);
    }
    return std::bit_cast<Value>(word);
}

// Writes `value` as a Tag::type at `at`, growing `to` with zero bytes as
// needed. `value` must convert to Tag::type without loss (BASE-43).
template <WireTag Tag, class V>
    requires Lossless<V, typename Tag::type>
void write(Bytes &to, ByteOffset at, V value) {
    using Value = typename Tag::type;
    using Word = std::make_unsigned_t<Value>;
    const std::size_t start = detail::prepared_start(to, at, sizeof(Value));
    const auto word = std::bit_cast<Word>(static_cast<Value>(value));
    for (std::size_t index = 0; index < sizeof(Value); ++index) {
        const auto shift =
            static_cast<unsigned>((sizeof(Value) - 1 - index) * detail::codec_byte_bits);
        to[start + index] = static_cast<std::uint8_t>(static_cast<std::uint64_t>(word) >> shift);
    }
}

// The UUID at `at`: its sixteen bytes, as they are.
inline Uuid read_uuid(ByteView from, ByteOffset at) {
    Uuid::Bytes bytes{};
    const std::size_t start = detail::checked_start(from.size(), at, bytes.size());
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] = from[start + index];
    }
    return Uuid::from_bytes(bytes);
}

inline void write_uuid(Bytes &to, ByteOffset at, const Uuid &uuid) {
    const std::size_t start = detail::prepared_start(to, at, uuid.bytes().size());
    for (std::size_t index = 0; index < uuid.bytes().size(); ++index) {
        to[start + index] = uuid.bytes()[index];
    }
}

} // namespace gyldan::base
