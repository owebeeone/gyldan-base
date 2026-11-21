// The CRC-32C instructions (BASE-31) for arm64 macOS with Apple clang:
// ARMv8's crc32c. They are mandatory from ARMv8.1, and every processor arm64
// macOS runs on implements a later version, so they are always present, and
// the compiler's default arm64 macOS target already enables them: these
// functions need no target attribute. Selected by the include path; see the
// platforms section of CMakeLists.txt. Not an interface.
#pragma once

#include <arm_acle.h>

#include <cstddef>
#include <cstdint>

#include "gyldan/base/bytes.h"
#include "gyldan/base/detail/crc32c_portable.h"

namespace gyldan::base::detail {

// Whether this processor has the instructions: always, on arm64 macOS.
constexpr bool crc32c_hardware_present() noexcept {
    return true;
}

// The register after `bytes`, from `state`.
inline std::uint32_t crc32c_hardware_serial(std::uint32_t state, ByteView bytes) noexcept {
    std::size_t offset = 0;
    for (; bytes.size() - offset >= crc32c_word_bytes; offset += crc32c_word_bytes) {
        state = __crc32cd(state, crc32c_word(bytes.data() + offset));
    }
    for (; offset < bytes.size(); ++offset) {
        state = __crc32cb(state, bytes[offset]);
    }
    return state;
}

// The registers after each of three equal lanes of `bytes`, each lane whole
// words; the first continues from `state`.
inline Crc32cLanes crc32c_hardware_lanes(std::uint32_t state, ByteView bytes) noexcept {
    const std::size_t lane = bytes.size() / crc32c_lane_count;
    const std::uint8_t *const first = bytes.data();
    const std::uint8_t *const second = first + lane;
    const std::uint8_t *const third = second + lane;
    Crc32cLanes lanes{state, crc32c_lane_start, crc32c_lane_start};
    for (std::size_t offset = 0; offset < lane; offset += crc32c_word_bytes) {
        lanes.first = __crc32cd(lanes.first, crc32c_word(first + offset));
        lanes.second = __crc32cd(lanes.second, crc32c_word(second + offset));
        lanes.third = __crc32cd(lanes.third, crc32c_word(third + offset));
    }
    return lanes;
}

} // namespace gyldan::base::detail
