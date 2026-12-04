#pragma once
#include "grokwatch/settings_scene.hpp"

namespace gwapp {
template<class Canvas>
void drawScene(Canvas& canvas, const grokwatch::SettingsScene& scene) {
    using grokwatch::SettingsShape;
    const lgfx::IFont* const fonts[]{&lgfx::fonts::FreeSans12pt7b, &lgfx::fonts::FreeSans18pt7b,
                                   &lgfx::fonts::FreeSansBold18pt7b, &lgfx::fonts::FreeSansBold24pt7b};
    canvas.fillScreen(0u);
    canvas.setTextDatum(lgfx::textdatum_t::top_left);
    for (unsigned i = 0; i < scene.count; ++i) {
        const auto& item = scene.items[i];
        const auto& r = item.bounds;
        switch (item.shape) {
            case SettingsShape::Text:
                canvas.setTextColor(item.color);
                canvas.drawString(item.text.data(), r.x, r.y, fonts[static_cast<unsigned>(item.font)]);
                break;
            case SettingsShape::RoundRect:
                canvas.fillRoundRect(r.x, r.y, r.w, r.h, item.radius, item.color);
                break;
            case SettingsShape::Circle:
                canvas.fillCircle(r.x + r.w / 2, r.y + r.h / 2, r.w / 2, item.color);
                break;
            case SettingsShape::Arc:
                canvas.fillArc(r.x + r.w / 2, r.y + r.h / 2, r.w / 2, item.radius,
                               item.startAngle, item.startAngle + item.sweepAngle, item.color);
                break;
        }
    }
}
}
