// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_BUNDLEERASURECODE_H
#define __INET_BUNDLEERASURECODE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Systematic two-of-three code for a single application record. Each
 * symbol is an independent BPv7 application data unit. Its four-byte
 * prefix carries version, symbol index and original length (big endian).
 */
class BundleErasureCode
{
  public:
    using Bytes = std::vector<uint8_t>;
    using Symbols = std::array<Bytes, 3>;

    static Symbols encode(const Bytes& data)
    {
        if (data.empty() || data.size() > UINT16_MAX)
            throw std::invalid_argument("Expected a nonempty 16-bit record length");
        const auto half = (data.size() + 1) / 2;
        Symbols symbols;
        for (uint8_t index = 0; index < 3; index++)
            symbols[index] = {1, index, static_cast<uint8_t>(data.size() >> 8), static_cast<uint8_t>(data.size())};
        for (size_t i = 0; i < half; i++) {
            const uint8_t left = data[i];
            const uint8_t right = half + i < data.size() ? data[half + i] : 0;
            symbols[0].push_back(left);
            symbols[1].push_back(right);
            symbols[2].push_back(left ^ right);
        }
        return symbols;
    }

    /** Return the record once, when two distinct symbols have arrived. */
    std::optional<Bytes> receive(const Bytes& symbol)
    {
        if (symbol.size() < 5 || symbol[0] != 1 || symbol[1] > 2)
            throw std::invalid_argument("Invalid erasure symbol header");
        const size_t length = (symbol[2] << 8) | symbol[3];
        const size_t half = (length + 1) / 2;
        const auto index = symbol[1];
        if (!length || symbol.size() != half + 4 || (originalLength && originalLength != length))
            throw std::invalid_argument("Inconsistent erasure symbol length");
        if (!parts[index].empty()) {
            if (parts[index] != symbol)
                throw std::invalid_argument("Conflicting erasure symbol");
            return std::nullopt;
        }
        // Validate against the other symbols before committing, so a
        // rejected symbol cannot occupy a slot or change the record length.
        if (index == 1 && length % 2 && symbol.back() != 0)
            throw std::invalid_argument("Invalid erasure symbol padding");
        if (count == 0) {
            parts[index] = symbol;
            originalLength = length;
            count++;
            return std::nullopt;
        }
        const auto& left = index == 0 ? symbol : parts[0];
        const auto& right = index == 1 ? symbol : parts[1];
        const auto& parity = index == 2 ? symbol : parts[2];
        Bytes result(length);
        for (size_t i = 0; i < half; i++) {
            const auto offset = 4 + i;
            const uint8_t a = left.empty() ? right[offset] ^ parity[offset] : left[offset];
            const uint8_t b = right.empty() ? left[offset] ^ parity[offset] : right[offset];
            result[i] = a;
            if (half + i < length)
                result[half + i] = b;
            else if (b != 0)
                throw std::invalid_argument("Invalid erasure symbol padding");
            if (count == 2 && (a ^ b) != parity[offset])
                throw std::invalid_argument("Inconsistent erasure parity");
        }
        parts[index] = symbol;
        count++;
        return count == 2 ? std::optional<Bytes>(std::move(result)) : std::nullopt;
    }

  private:
    Symbols parts;
    size_t originalLength = 0;
    size_t count = 0;
};

} // namespace inet::dtn

#endif
