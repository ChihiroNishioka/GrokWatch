#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace grokwatch {
inline constexpr std::size_t nvsPageSize = 4096;
inline constexpr std::size_t nvsChunkSize = 512;
std::uint32_t nvsHeaderCrc(const std::uint8_t* header);

class NvsPrecheck {
public:
    explicit NvsPrecheck(std::size_t size);
    bool valid() const { return valid_; }
    bool chunk(const std::uint8_t* bytes, std::size_t size);
    bool ready() const { return valid_ && read_ == size_ && emptyPages_ >= 2; }

private:
    std::size_t size_;
    std::size_t read_ = 0;
    unsigned emptyPages_ = 0;
    bool valid_;
    bool emptyPage_ = false;
    std::array<std::uint8_t, 32> entryStates_{};
    std::size_t payloadEntries_ = 0;
};
}
