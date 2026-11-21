// The CRC-32C instructions (BASE-31) for little-endian AArch64 on Linux with
// GCC or Clang: ARMv8's crc32c, enabled for the functions that use it alone,
// so the rest of the program needs no target option. They are optional before
// ARMv8.1, so whether the processor has them is read from the hardware
// capabilities the kernel gives every process at start. Selected by the
// include path; see the platforms section of CMakeLists.txt. Not an interface.
#pragma once

#include <arm_acle.h>
#include <sys/auxv.h>

#include <cstddef>
#include <cstdint>

#include "gyldan/base/bytes.h"
#include "gyldan/base/detail/crc32c_portable.h"

namespace gyldan::base::detail {

inline constexpr unsigned long crc32c_hwcap_crc32 = 1UL << 7; // Linux's HWCAP_CRC32

// Whether this processor has the instructions. It reads the capabilities the
// kernel recorded for the process; that makes no system call.
inline bool crc32c_hardware_present() noexcept {
    return (getauxval(AT_HWCAP) & crc32c_hwcap_crc32) != 0UL;
}

// The register after `bytes`, from `state`. Only where the instructions are
// present.
[[gnu::target("+crc")]] inline std::uint32_t crc32c_hardware_serial(std::uint32_t state,
                                                                    ByteView bytes) noexcept {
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
// words; the first continues from `state`. Only where the instructions are
// present.
[[gnu::target("+crc")]] inline Crc32cLanes crc32c_hardware_lanes(std::uint32_t state,
                                                                 ByteView bytes) noexcept {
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
