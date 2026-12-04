#include "grokwatch/nvs_precheck.hpp"
#include <algorithm>

namespace grokwatch {
namespace {
std::uint32_t readLe32(const std::uint8_t* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[3]) << 24);
}
}

std::uint32_t nvsHeaderCrc(const std::uint8_t* header) {
    std::uint32_t crc = 0;
    for (unsigned i = 4; i < 28; ++i) {
        crc ^= header[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    return ~crc;
}

NvsPrecheck::NvsPrecheck(std::size_t size)
    : size_(size), valid_(size % nvsPageSize == 0 && size / nvsPageSize >= 3) {}

bool NvsPrecheck::chunk(const std::uint8_t* bytes, std::size_t size) {
    if (!valid_ || size != nvsChunkSize || read_ == size_) return valid_ = false;
    if (read_ % nvsPageSize == 0) {
        const auto state = readLe32(bytes);
        emptyPage_ = state == 0xffffffffu;
        if (!emptyPage_ && ((state != 0xfffffffeu && state != 0xfffffffcu) ||
                            bytes[8] != 0xfe || readLe32(bytes + 28) != nvsHeaderCrc(bytes)))
            return valid_ = false;
    }
    if (emptyPage_ && !std::all_of(bytes, bytes + size, [](auto byte) { return byte == 0xff; }))
        return valid_ = false;
    read_ += size;
    if (emptyPage_ && read_ % nvsPageSize == 0) ++emptyPages_;
    return true;
}
}
