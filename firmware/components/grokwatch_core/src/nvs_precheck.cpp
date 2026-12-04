#include "grokwatch/nvs_precheck.hpp"
#include <algorithm>

namespace grokwatch {
namespace {
constexpr std::size_t entrySize = 32;
constexpr std::size_t entryDataOffset = 64;
constexpr auto entryCount = (nvsPageSize - entryDataOffset) / entrySize;
constexpr unsigned written = 0b10;

std::uint32_t readLe32(const std::uint8_t* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[3]) << 24);
}

std::uint32_t crc32(const std::uint8_t* bytes, std::size_t size, std::uint32_t crc = 0xffffffffu) {
    crc = ~crc;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}

// IDF Item::calculateCrc32 covers the bytes before and after the CRC field.
bool validItemHeader(const std::uint8_t* item) {
    return readLe32(item + 4) == crc32(item + 8, entrySize - 8, crc32(item, 4));
}
}

std::uint32_t nvsHeaderCrc(const std::uint8_t* header) {
    return crc32(header + 4, 24);
}

NvsPrecheck::NvsPrecheck(std::size_t size)
    : size_(size), valid_(size % nvsPageSize == 0 && size / nvsPageSize >= 3) {}

bool NvsPrecheck::chunk(const std::uint8_t* bytes, std::size_t size) {
    if (!valid_ || size != nvsChunkSize || read_ == size_) return valid_ = false;
    const auto pageOffset = read_ % nvsPageSize;
    if (pageOffset == 0) {
        const auto state = readLe32(bytes);
        emptyPage_ = state == 0xffffffffu;
        if (!emptyPage_ && ((state != 0xfffffffeu && state != 0xfffffffcu) ||
                            bytes[8] != 0xfe || readLe32(bytes + 28) != nvsHeaderCrc(bytes)))
            return valid_ = false;
        std::copy_n(bytes + entrySize, entryStates_.size(), entryStates_.begin());
        payloadEntries_ = 0;
    }
    if (emptyPage_) {
        if (!std::all_of(bytes, bytes + size, [](auto byte) { return byte == 0xff; }))
            return valid_ = false;
    } else {
        for (auto offset = pageOffset == 0 ? entryDataOffset : 0; offset < size; offset += entrySize) {
            const auto entry = (pageOffset + offset - entryDataOffset) / entrySize;
            const auto state = (entryStates_[entry / 4] >> (2 * (entry % 4))) & 3u;
            if (payloadEntries_ != 0) {
                if (state != written) return valid_ = false;
                --payloadEntries_;
            } else if (state == written) {
                const auto* item = bytes + offset;
                const auto span = item[2];
                if (!validItemHeader(item) || span == 0 || span > entryCount - entry)
                    return valid_ = false;
                payloadEntries_ = span - 1;
            }
        }
    }
    read_ += size;
    if (emptyPage_ && read_ % nvsPageSize == 0) ++emptyPages_;
    return true;
}
}
