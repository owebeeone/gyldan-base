// SHA-256 over a view of bytes, in one call or incrementally (BASE-31), as
// FIPS 180-4 specifies. Fixed state; it allocates nothing.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "gyldan/base/bytes.h"
#include "gyldan/base/error.h"

namespace gyldan::base {

namespace detail {

inline constexpr std::size_t sha256_block_bytes = 64;
inline constexpr std::size_t sha256_length_bytes = 8;
inline constexpr std::size_t sha256_word_bytes = 4;
inline constexpr std::size_t sha256_rounds = 64;
inline constexpr std::size_t sha256_block_words = sha256_block_bytes / sha256_word_bytes;
inline constexpr unsigned sha256_byte_bits = 8;
inline constexpr std::uint8_t sha256_first_pad_byte = 0x80;
// A message is at most 2^64 - 1 bits long.
inline constexpr std::uint64_t sha256_largest_message_bytes =
    std::numeric_limits<std::uint64_t>::max() / sha256_byte_bits;

inline constexpr std::array<std::uint32_t, sha256_rounds> sha256_round_constants{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

inline constexpr std::array<std::uint32_t, 8> sha256_initial_state{
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
};

} // namespace detail

class Sha256 {
  public:
    using Digest = std::array<std::uint8_t, 32>;

    // Throws InvalidArgument, result_does_not_fit, for a message longer than
    // SHA-256 allows; only a view of more than 2^61 bytes can be.
    static constexpr Digest of(ByteView bytes) {
        Sha256 hash;
        hash.add(bytes);
        return hash.finish();
    }

    // Throws InvalidArgument, result_does_not_fit, before changing anything,
    // when the message would be longer than SHA-256 allows.
    constexpr void add(ByteView bytes) {
        if (static_cast<std::uint64_t>(bytes.size()) >
            detail::sha256_largest_message_bytes - length_) {
            throw InvalidArgument(ArgumentFault::result_does_not_fit);
        }
        length_ += bytes.size();
        while (!bytes.empty()) {
            const std::size_t take = std::min(bytes.size(), detail::sha256_block_bytes - filled_);
            std::copy_n(bytes.begin(), take, block_.begin() + static_cast<std::ptrdiff_t>(filled_));
            filled_ += take;
            bytes = bytes.subspan(take);
            if (filled_ == detail::sha256_block_bytes) {
                compress();
                filled_ = 0;
            }
        }
    }

    // The digest of everything added so far. It finishes a copy, so it can
    // be asked again, and more can be added afterwards.
    constexpr Digest finish() const noexcept {
        Sha256 copy = *this;
        return copy.finish_in_place();
    }

  private:
    constexpr Digest finish_in_place() noexcept {
        const std::uint64_t length_bits = length_ * detail::sha256_byte_bits;
        block_[filled_] = detail::sha256_first_pad_byte;
        ++filled_;
        if (filled_ > detail::sha256_block_bytes - detail::sha256_length_bytes) {
            std::fill(block_.begin() + static_cast<std::ptrdiff_t>(filled_), block_.end(),
                      std::uint8_t{});
            compress();
            filled_ = 0;
        }
        const auto length_at = detail::sha256_block_bytes - detail::sha256_length_bytes;
        std::fill(block_.begin() + static_cast<std::ptrdiff_t>(filled_),
                  block_.begin() + static_cast<std::ptrdiff_t>(length_at), std::uint8_t{});
        for (std::size_t index = 0; index < detail::sha256_length_bytes; ++index) {
            const auto shift = static_cast<unsigned>((detail::sha256_length_bytes - 1 - index) *
                                                     detail::sha256_byte_bits);
            block_[length_at + index] = static_cast<std::uint8_t>(length_bits >> shift);
        }
        compress();
        Digest digest{};
        for (std::size_t word = 0; word < state_.size(); ++word) {
            for (std::size_t byte = 0; byte < detail::sha256_word_bytes; ++byte) {
                const auto shift = static_cast<unsigned>((detail::sha256_word_bytes - 1 - byte) *
                                                         detail::sha256_byte_bits);
                digest[word * detail::sha256_word_bytes + byte] =
                    static_cast<std::uint8_t>(state_[word] >> shift);
            }
        }
        return digest;
    }

    constexpr void compress() noexcept {
        std::array<std::uint32_t, detail::sha256_rounds> schedule{};
        for (std::size_t index = 0; index < detail::sha256_block_words; ++index) {
            std::uint32_t word = 0;
            for (std::size_t byte = 0; byte < detail::sha256_word_bytes; ++byte) {
                word = (word << detail::sha256_byte_bits) |
                       block_[index * detail::sha256_word_bytes + byte];
            }
            schedule[index] = word;
        }
        for (std::size_t index = detail::sha256_block_words; index < detail::sha256_rounds;
             ++index) {
            const std::uint32_t before15 = schedule[index - 15];
            const std::uint32_t before2 = schedule[index - 2];
            const std::uint32_t sigma0 =
                std::rotr(before15, 7) ^ std::rotr(before15, 18) ^ (before15 >> 3);
            const std::uint32_t sigma1 =
                std::rotr(before2, 17) ^ std::rotr(before2, 19) ^ (before2 >> 10);
            schedule[index] = schedule[index - 16] + sigma0 + schedule[index - 7] + sigma1;
        }
        std::array<std::uint32_t, 8> v = state_;
        for (std::size_t round = 0; round < detail::sha256_rounds; ++round) {
            const std::uint32_t sum1 =
                std::rotr(v[4], 6) ^ std::rotr(v[4], 11) ^ std::rotr(v[4], 25);
            const std::uint32_t choose = (v[4] & v[5]) ^ (~v[4] & v[6]);
            const std::uint32_t first =
                v[7] + sum1 + choose + detail::sha256_round_constants[round] + schedule[round];
            const std::uint32_t sum0 =
                std::rotr(v[0], 2) ^ std::rotr(v[0], 13) ^ std::rotr(v[0], 22);
            const std::uint32_t majority = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            const std::uint32_t second = sum0 + majority;
            v = {first + second, v[0], v[1], v[2], v[3] + first, v[4], v[5], v[6]};
        }
        for (std::size_t index = 0; index < state_.size(); ++index) {
            state_[index] += v[index];
        }
    }

    std::array<std::uint32_t, 8> state_ = detail::sha256_initial_state;
    std::array<std::uint8_t, detail::sha256_block_bytes> block_{};
    std::size_t filled_ = 0;
    std::uint64_t length_ = 0;
};

} // namespace gyldan::base
