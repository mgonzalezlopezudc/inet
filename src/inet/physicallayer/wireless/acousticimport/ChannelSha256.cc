// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/ChannelSha256.h"

#include <array>
#include <cstring>

namespace inet::physicallayer::channelimport {

namespace {

// FIPS 180-4, sections 4.2.2, 5.3.3 and 6.2.
constexpr std::array<uint32_t, 64> roundConstants {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

uint32_t rotateRight(uint32_t value, unsigned int distance)
{
    return (value >> distance) | (value << (32 - distance));
}

void compress(std::array<uint32_t, 8>& digest, const unsigned char *block)
{
    std::array<uint32_t, 64> words;
    for (size_t i = 0; i < 16; ++i) {
        const auto bytes = block + 4 * i;
        words[i] = (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) | (uint32_t(bytes[2]) << 8) | bytes[3];
    }
    for (size_t i = 16; i < words.size(); ++i) {
        const uint32_t earlier = words[i - 15], later = words[i - 2];
        const uint32_t sigma0 = rotateRight(earlier, 7) ^ rotateRight(earlier, 18) ^ (earlier >> 3);
        const uint32_t sigma1 = rotateRight(later, 17) ^ rotateRight(later, 19) ^ (later >> 10);
        words[i] = sigma1 + words[i - 7] + sigma0 + words[i - 16];
    }

    auto [a, b, c, d, e, f, g, h] = digest;
    for (size_t i = 0; i < words.size(); ++i) {
        const uint32_t sigma1 = rotateRight(e, 6) ^ rotateRight(e, 11) ^ rotateRight(e, 25);
        const uint32_t choose = (e & f) ^ (~e & g);
        const uint32_t temp1 = h + sigma1 + choose + roundConstants[i] + words[i];
        const uint32_t sigma0 = rotateRight(a, 2) ^ rotateRight(a, 13) ^ rotateRight(a, 22);
        const uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        h = g; g = f; f = e;
        e = d + temp1;
        d = c; c = b; b = a;
        a = temp1 + sigma0 + majority;
    }
    const std::array<uint32_t, 8> state {a, b, c, d, e, f, g, h};
    for (size_t i = 0; i < digest.size(); ++i)
        digest[i] += state[i];
}

} // namespace

std::string sha256(std::string_view input)
{
    if (input.size() > UINT64_MAX / 8)
        throw cRuntimeError("SHA-256 input exceeds the bit-length field");
    const uint64_t bitLength = static_cast<uint64_t>(input.size()) * 8;
    std::array<uint32_t, 8> digest {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    while (input.size() >= 64) {
        compress(digest, reinterpret_cast<const unsigned char *>(input.data()));
        input.remove_prefix(64);
    }
    std::array<unsigned char, 128> tail {};
    if (!input.empty())
        std::memcpy(tail.data(), input.data(), input.size());
    tail[input.size()] = 0x80;
    const size_t paddedSize = input.size() < 56 ? 64 : 128;
    for (unsigned int i = 0; i < 8; ++i)
        tail[paddedSize - 1 - i] = static_cast<unsigned char>(bitLength >> (8 * i));
    compress(digest, tail.data());
    if (paddedSize == 128)
        compress(digest, tail.data() + 64);

    static constexpr char hex[] = "0123456789abcdef";
    std::string result;
    result.reserve(64);
    for (uint32_t word : digest)
        for (int shift = 28; shift >= 0; shift -= 4)
            result.push_back(hex[(word >> shift) & 0x0f]);
    return result;
}

} // namespace inet::physicallayer::channelimport
