#include "gw_test.hpp"
#include "grokwatch/font_metrics.hpp"
#include "../gfxff_fonts.hpp"

using namespace grokwatch;

TEST(settings_font_advances_match_gfxff) {
    for (auto face : {FontFace::Small, FontFace::Body, FontFace::Bold, FontFace::Large}) {
        const auto& font = gfxffFont(face);
        CHECK_EQ(lineHeight(face), font.yAdvance);
        for (int c = 0x20; c <= 0x7e; ++c) {
            const auto ch = static_cast<char>(c);
            CHECK_EQ(textWidth({&ch, 1}, face), font.glyph[c - font.first].xAdvance);
        }
    }
}
