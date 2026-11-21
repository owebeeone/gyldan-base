// The CRC-32C instructions (BASE-31) for x86-64 with MSVC: SSE4.2's crc32,
// which MSVC compiles without a target option. Selected by the include path;
// see the platforms section of CMakeLists.txt. Not an interface.
#pragma once

#include <intrin.h>
#include <nmmintrin.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "gyldan/base/bytes.h"
#include "gyldan/base/detail/crc32c_portable.h"

namespace gyldan::base::detail {

inline constexpr int crc32c_cpuid_leaf = 1;
inline constexpr std::size_t crc32c_cpuid_ecx = 2;
inline constexpr std::uint32_t crc32c_cpuid_sse42 = std::uint32_t{1} << 20;

// Whether this processor has the instructions. It asks the processor.
inline bool crc32c_hardware_present() noexcept {
    std::array<int, 4> registers{};
    __cpuid(registers.data(), crc32c_cpuid_leaf);
    return (static_cast<std::uint32_t>(registers[crc32c_cpuid_ecx]) & crc32c_cpuid_sse42) != 0U;
}

// The register after `bytes`, from `state`. Only where the instructions are
// present.
inline std::uint32_t crc32c_hardware_serial(std::uint32_t state, ByteView bytes) noexcept {
    std::uint64_t wide = state;
    std::size_t offset = 0;
    for (; bytes.size() - offset >= crc32c_word_bytes; offset += crc32c_word_bytes) {
        wide = _mm_crc32_u64(wide, crc32c_word(bytes.data() + offset));
    }
    auto narrow = static_cast<std::uint32_t>(wide);
    for (; offset < bytes.size(); ++offset) {
        narrow = _mm_crc32_u8(narrow, bytes[offset]);
    }
    return narrow;
}

// The registers after each of three equal lanes of `bytes`, each lane whole
// words; the first continues from `state`. Only where the instructions are
// present.
inline Crc32cLanes crc32c_hardware_lanes(std::uint32_t state, ByteView bytes) noexcept {
    const std::size_t lane = bytes.size() / crc32c_lane_count;
    const std::uint8_t *const first = bytes.data();
    const std::uint8_t *const second = first + lane;
    const std::uint8_t *const third = second + lane;
    std::uint64_t first_state = state;
    std::uint64_t second_state = crc32c_lane_start;
    std::uint64_t third_state = crc32c_lane_start;
    for (std::size_t offset = 0; offset < lane; offset += crc32c_word_bytes) {
        first_state = _mm_crc32_u64(first_state, crc32c_word(first + offset));
        second_state = _mm_crc32_u64(second_state, crc32c_word(second + offset));
        third_state = _mm_crc32_u64(third_state, crc32c_word(third + offset));
    }
    return {static_cast<std::uint32_t>(first_state), static_cast<std::uint32_t>(second_state),
            static_cast<std::uint32_t>(third_state)};
}

} // namespace gyldan::base::detail
