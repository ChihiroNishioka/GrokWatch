#pragma once
#include <cstdint>
#include "grokwatch/font_metrics.hpp"

// Minimal declarations needed by the GFXFF data headers on the host.
struct GFXglyph {
    std::uint16_t bitmapOffset;
    std::uint8_t width, height, xAdvance;
    std::int8_t xOffset, yOffset;
};
struct GFXfont {
    const std::uint8_t* bitmap;
    const GFXglyph* glyph;
    std::uint16_t first, last;
    std::uint8_t yAdvance;
};

#define PROGMEM
#include "FreeSans12pt7b.h"
#include "FreeSans18pt7b.h"
#include "FreeSansBold18pt7b.h"
#include "FreeSansBold24pt7b.h"
#undef PROGMEM

inline const GFXfont& gfxffFont(grokwatch::FontFace face) {
    using grokwatch::FontFace;
    switch (face) {
        case FontFace::Small: return FreeSans12pt7b;
        case FontFace::Body: return FreeSans18pt7b;
        case FontFace::Bold: return FreeSansBold18pt7b;
        case FontFace::Large: return FreeSansBold24pt7b;
    }
    return FreeSans12pt7b;
}
