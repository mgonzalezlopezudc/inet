// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONBATCH_H
#define __INET_MARINEOBSERVATIONBATCH_H

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <set>

#include "inet/applications/maritime/MarineNumericReading.h"
#include "inet/applications/maritime/MarineObservationCodec.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Packs several numeric samples into one observation payload. Each sample needs a distinct sequence
 * matching its reading and a generation time no later than the outer creation time. Invalid input
 * rejects the whole batch.
 */
class MarineObservationBatch
{
  public:
    static constexpr int PREFIX_BYTES = 3;
    static constexpr int ITEM_BYTES = 18 + MarineNumericReading::BYTES;

    /**
     * Preserves an individual sample's sequence and generation time in nanoseconds within a
     * batch.
     */
    struct Item {
        uint64_t sampleSequence;
        uint64_t generationNs;
        std::array<uint8_t, MarineNumericReading::BYTES> reading;
    };

  private:
    static uint64_t readUint64(const uint8_t *bytes)
    {
        uint64_t value = 0;
        for (int i = 0; i < 8; ++i)
            value = (value << 8) | bytes[i];
        return value;
    }

    static void appendUint64(std::vector<uint8_t>& bytes, uint64_t value)
    {
        for (int i = 7; i >= 0; --i)
            bytes.push_back(value >> (i * 8));
    }

    static bool validItem(const Item& item, uint64_t outerCreationNs)
    {
        return item.generationNs <= outerCreationNs &&
               MarineObservationCodec::decodeTimestamp(item.generationNs).has_value() &&
               MarineNumericReading::isValid(item.reading.data(), item.reading.size()) &&
               item.sampleSequence == readUint64(item.reading.data() + 2);
    }

  public:
    /**
     * Return no bytes for an empty batch, duplicate sequence, invalid sample or exceeded item or
     * byte limit.
     */
    static std::optional<std::vector<uint8_t>> encode(const std::vector<Item>& items, uint64_t outerCreationNs,
                                                       size_t maxItems, size_t maxBytes)
    {
        if (items.empty() || items.size() > maxItems || items.size() > std::numeric_limits<uint16_t>::max() ||
            maxBytes < PREFIX_BYTES || items.size() > (maxBytes - PREFIX_BYTES) / ITEM_BYTES)
            return std::nullopt;
        std::set<uint64_t> seen;
        std::vector<uint8_t> bytes;
        bytes.reserve(PREFIX_BYTES + items.size() * ITEM_BYTES);
        bytes.push_back(1);
        bytes.push_back(items.size() >> 8);
        bytes.push_back(items.size());
        for (const auto& item : items) {
            if (!validItem(item, outerCreationNs) || !seen.insert(item.sampleSequence).second)
                return std::nullopt;
            appendUint64(bytes, item.sampleSequence);
            appendUint64(bytes, item.generationNs);
            bytes.push_back(0);
            bytes.push_back(MarineNumericReading::BYTES);
            bytes.insert(bytes.end(), item.reading.begin(), item.reading.end());
        }
        return bytes;
    }

    /** Validate all samples and require an exact length match before returning the ordered batch. */
    static std::optional<std::vector<Item>> decode(const uint8_t *bytes, size_t length, uint64_t outerCreationNs,
                                                    size_t maxItems, size_t maxBytes)
    {
        if (length < PREFIX_BYTES || length > maxBytes || bytes[0] != 1)
            return std::nullopt;
        size_t count = (size_t(bytes[1]) << 8) | bytes[2];
        if (count == 0 || count > maxItems || length != PREFIX_BYTES + count * ITEM_BYTES)
            return std::nullopt;
        std::set<uint64_t> seen;
        std::vector<Item> items;
        items.reserve(count);
        size_t offset = PREFIX_BYTES;
        for (size_t i = 0; i < count; ++i, offset += ITEM_BYTES) {
            if (bytes[offset + 16] != 0 || bytes[offset + 17] != MarineNumericReading::BYTES)
                return std::nullopt;
            Item item{readUint64(bytes + offset), readUint64(bytes + offset + 8), {}};
            std::copy_n(bytes + offset + 18, item.reading.size(), item.reading.begin());
            if (!validItem(item, outerCreationNs) || !seen.insert(item.sampleSequence).second)
                return std::nullopt;
            items.push_back(item);
        }
        return items;
    }
};

} // namespace inet

#endif
