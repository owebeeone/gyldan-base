// No CRC-32C instructions (BASE-31) are used on this platform: every update
// is the software one. These functions keep crc32c.h the same on every
// platform; they are correct, but never selected. Selected by the include
// path; see the platforms section of CMakeLists.txt. Not an interface.
#pragma once

#include <cstddef>
#include <cstdint>

#include "gyldan/base/bytes.h"
#include "gyldan/base/detail/crc32c_portable.h"

namespace gyldan::base::detail {

// Whether the instructions are used: never, on this platform.
constexpr bool crc32c_hardware_present() noexcept {
    return false;
}

// The register after `bytes`, from `state`.
inline std::uint32_t crc32c_hardware_serial(std::uint32_t state, ByteView bytes) noexcept {
    return crc32c_software_update(state, bytes);
}

// The registers after each of three equal lanes of `bytes`; the first
// continues from `state`.
inline Crc32cLanes crc32c_hardware_lanes(std::uint32_t state, ByteView bytes) noexcept {
    const std::size_t lane = bytes.size() / crc32c_lane_count;
    return {crc32c_software_update(state, bytes.first(lane)),
            crc32c_software_update(crc32c_lane_start, bytes.subspan(lane, lane)),
            crc32c_software_update(crc32c_lane_start, bytes.subspan(2 * lane))};
}

} // namespace gyldan::base::detail
