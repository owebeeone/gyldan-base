// CRC-32C over a view of bytes, in one call or incrementally (BASE-31).
//
// The Castagnoli polynomial, reflected, with an all-ones initial state and a
// final complement, as RFC 3720 specifies. A Checksum32 is written into
// stored bytes like any other number: big-endian, through the byte codec.
//
// At run time the processor's CRC-32C instructions are used where the build
// can reach them and the processor has them; otherwise, and in constant
// evaluation, a software update. Both give the same checksum. The platform's
// detail/crc32c_hardware.h is selected by the include path.
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <type_traits>

#include "gyldan/base/bytes.h"
#include "gyldan/base/detail/crc32c_hardware.h"
#include "gyldan/base/detail/crc32c_portable.h"
#include "gyldan/base/number.h"

namespace gyldan::base {

class Crc32c;

// A 32-bit checksum. A typed number: it compares, and nothing else.
class Checksum32 : public TypedNumber<Checksum32, std::uint32_t> {
  private:
    friend struct NumberAccess;
    friend class Crc32c;

    constexpr explicit Checksum32(std::uint32_t value) noexcept : TypedNumber(value) {}

    static constexpr Checksum32 from_representation(std::uint32_t value) noexcept {
        return Checksum32(value);
    }
};

namespace detail {

// Whether this process uses the instructions. The processor is asked once.
inline bool crc32c_hardware_selected() noexcept {
    static const bool present = crc32c_hardware_present();
    return present;
}

// The register after `bytes`, from `state`, with the instructions. A long
// run goes three lanes at a time, longest lanes first; the rest goes in
// order. Only where the instructions are present.
inline std::uint32_t crc32c_hardware_update(std::uint32_t state, ByteView bytes) noexcept {
    for (const Crc32cZeroRun *const lane : {&crc32c_long_lane, &crc32c_short_lane}) {
        const std::size_t group = crc32c_lane_count * lane->bytes();
        for (; bytes.size() >= group; bytes = bytes.subspan(group)) {
            const Crc32cLanes lanes = crc32c_hardware_lanes(state, bytes.first(group));
            state = lane->advance(lane->advance(lanes.first) ^ lanes.second) ^ lanes.third;
        }
    }
    return crc32c_hardware_serial(state, bytes);
}

} // namespace detail

class Crc32c {
  public:
    static constexpr Checksum32 of(ByteView bytes) noexcept {
        Crc32c crc;
        crc.add(bytes);
        return crc.value();
    }

    constexpr void add(ByteView bytes) noexcept {
        if (std::is_constant_evaluated()) {
            state_ = detail::crc32c_software_update(state_, bytes);
        } else if (detail::crc32c_hardware_selected()) {
            state_ = detail::crc32c_hardware_update(state_, bytes);
        } else {
            state_ = detail::crc32c_software_update(state_, bytes);
        }
    }

    // The checksum of everything added so far. Adding more afterwards
    // continues from where it was.
    constexpr Checksum32 value() const noexcept {
        return Checksum32(state_ ^ detail::crc32c_final_xor);
    }

  private:
    std::uint32_t state_ = detail::crc32c_initial;
};

} // namespace gyldan::base
