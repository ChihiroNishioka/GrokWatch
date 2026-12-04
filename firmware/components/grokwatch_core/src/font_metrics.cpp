#include "grokwatch/font_metrics.hpp"
#include <array>

namespace grokwatch {
namespace {
// xAdvance tables from the FreeSans GFXFF fonts in M5GFX 0.2.30.
constexpr std::array<std::array<int, 95>, 4> advances{{
    {{
        6, 8, 8, 13, 13, 21, 16, 5, 8, 8, 9, 14, 7, 8, 6, 7,
        13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 6, 6, 14, 14, 14, 13,
        24, 16, 16, 17, 17, 15, 14, 18, 17, 7, 13, 16, 14, 20, 18, 19,
        16, 19, 17, 16, 15, 17, 15, 22, 16, 16, 15, 7, 7, 7, 11, 13,
        6, 13, 13, 12, 13, 13, 7, 13, 13, 5, 6, 12, 5, 19, 13, 13,
        13, 13, 8, 12, 7, 13, 12, 17, 11, 11, 12, 8, 6, 8, 12,
    }},
    {{
        9, 12, 12, 19, 19, 31, 23, 7, 12, 12, 14, 20, 10, 12, 9, 10,
        19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 9, 9, 20, 20, 20, 19,
        36, 23, 23, 25, 24, 22, 21, 27, 25, 10, 18, 24, 20, 30, 26, 27,
        23, 27, 25, 23, 22, 25, 23, 33, 23, 24, 22, 10, 10, 10, 16, 19,
        9, 19, 20, 18, 20, 19, 10, 19, 19, 8, 9, 18, 7, 28, 19, 19,
        20, 20, 12, 17, 10, 19, 17, 25, 17, 17, 17, 12, 9, 12, 18,
    }},
    {{
        10, 12, 17, 19, 19, 31, 25, 9, 12, 12, 14, 20, 9, 12, 9, 10,
        19, 19, 19, 19, 19, 19, 19, 19, 19, 19, 9, 9, 20, 20, 20, 21,
        34, 24, 25, 25, 25, 23, 22, 27, 26, 11, 20, 25, 22, 30, 26, 27,
        24, 27, 25, 24, 23, 26, 23, 34, 24, 22, 21, 12, 10, 12, 20, 19,
        9, 20, 22, 20, 22, 20, 12, 21, 21, 10, 10, 20, 9, 31, 21, 21,
        22, 22, 14, 19, 12, 21, 19, 27, 19, 19, 18, 14, 10, 14, 18,
    }},
    {{
        13, 16, 22, 26, 26, 42, 34, 12, 16, 16, 18, 27, 12, 16, 12, 13,
        26, 26, 26, 26, 26, 26, 26, 26, 26, 26, 12, 12, 27, 27, 27, 29,
        46, 33, 33, 34, 34, 31, 30, 36, 35, 15, 27, 34, 29, 41, 35, 37,
        32, 37, 34, 32, 30, 35, 31, 45, 32, 30, 29, 16, 13, 16, 27, 26,
        12, 27, 29, 26, 29, 27, 16, 29, 28, 13, 13, 27, 13, 42, 29, 29,
        29, 29, 18, 26, 16, 29, 25, 37, 26, 26, 24, 18, 13, 18, 23,
    }},
}};
constexpr std::array heights{29, 42, 42, 56};
}

int textWidth(std::string_view text, FontFace face) {
    const auto& table = advances[static_cast<unsigned>(face)];
    int width = 0;
    for (const unsigned char c : text) width += table[(c >= 32 && c <= 126 ? c : '?') - 32];
    return width;
}

int lineHeight(FontFace face) {
    return heights[static_cast<unsigned>(face)];
}

std::string displaySsid(std::string_view name, FontFace face) {
    std::string label;
    for (std::size_t i = 0; i < name.size();) {
        const auto c = static_cast<unsigned char>(name[i++]);
        if (c >= 32 && c <= 126) {
            label += static_cast<char>(c);
            continue;
        }
        label += '?';
        const int length = c >= 0xc2 && c <= 0xf4 ? (c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4) : 1;
        for (int j = 1; j < length && i < name.size() && (name[i] & 0xc0) == 0x80; ++j) ++i;
    }
    constexpr int limit = 220;
    int width = textWidth(label, face);
    if (width <= limit) return label;
    const int dots = textWidth("...", face);
    while (width + dots > limit) {
        width -= textWidth({&label.back(), 1}, face);
        label.pop_back();
    }
    return label + "...";
}
}
