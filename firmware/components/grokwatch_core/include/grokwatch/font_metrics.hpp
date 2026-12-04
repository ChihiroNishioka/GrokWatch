#pragma once
#include <string>
#include <string_view>

namespace grokwatch {
enum class FontFace { Small, Body, Bold, Large };
int textWidth(std::string_view text, FontFace face);
int lineHeight(FontFace face);
std::string displaySsid(std::string_view name, FontFace face);
}
