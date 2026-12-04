#include "gfxff_fonts.hpp"
#include "settings_snapshot_cases.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace {
using namespace grokwatch;
constexpr int side = 466;
constexpr int center = side / 2;
using Bytes = std::vector<std::uint8_t>;

class Raster {
public:
    Raster() : pixels_(side * (1 + side * 3)) {
        paint({0, 0, side, side}, 0x202020, [](int x, int y) {
            const int dx = x - center;
            const int dy = y - center;
            return dx * dx + dy * dy >= center * center;
        });
    }

    void draw(const SettingsItem& item) {
        const auto& r = item.bounds;
        const int cx = r.x + r.w / 2;
        const int cy = r.y + r.h / 2;
        switch (item.shape) {
            case SettingsShape::Text: text(item); break;
            case SettingsShape::Circle:
                paint(r, item.color, [&](int x, int y) {
                    const int dx = x - cx;
                    const int dy = y - cy;
                    return dx * dx + dy * dy <= r.w * r.w / 4;
                });
                break;
            case SettingsShape::RoundRect: {
                const int radius = std::min({item.radius, r.w / 2, r.h / 2});
                paint(r, item.color, [&](int x, int y) {
                    const int dx = x - std::clamp(x, r.x + radius, r.x + r.w - radius);
                    const int dy = y - std::clamp(y, r.y + radius, r.y + r.h - radius);
                    return dx * dx + dy * dy <= radius * radius;
                });
                break;
            }
            case SettingsShape::Arc:
                paint(r, item.color, [&](int x, int y) {
                    const int dx = x - cx;
                    const int dy = y - cy;
                    const int distance = dx * dx + dy * dy;
                    if (distance < item.radius * item.radius || distance > r.w * r.w / 4) return false;
                    constexpr double deg = 180.0 / 3.14159265358979323846;
                    const double angle = std::fmod(std::atan2(dy, dx) * deg - item.startAngle + 720, 360);
                    return angle <= item.sweepAngle;
                });
                break;
        }
    }

    const Bytes& pixels() const { return pixels_; }

private:
    void pixel(int x, int y, std::uint32_t color) {
        if (x < 0 || x >= side || y < 0 || y >= side) return;
        const auto offset = y * (1 + side * 3) + 1 + x * 3;
        pixels_[offset] = color >> 16;
        pixels_[offset + 1] = color >> 8;
        pixels_[offset + 2] = color;
    }

    template<class Predicate>
    void paint(SettingsRect rect, std::uint32_t color, Predicate contains) {
        for (int y = rect.y; y < rect.y + rect.h; ++y)
            for (int x = rect.x; x < rect.x + rect.w; ++x)
                if (contains(x, y)) pixel(x, y, color);
    }

    void text(const SettingsItem& item) {
        const auto& font = gfxffFont(item.font);
        int pen = item.bounds.x;
        const int baseline = item.bounds.y + font.yAdvance * 3 / 4;
        for (unsigned char c : std::string_view(item.text.data())) {
            if (c < font.first || c > font.last) c = '?';
            const auto& glyph = font.glyph[c - font.first];
            for (int y = 0; y < glyph.height; ++y) {
                for (int x = 0; x < glyph.width; ++x) {
                    const int bit = y * glyph.width + x;
                    if (font.bitmap[glyph.bitmapOffset + bit / 8] & (0x80 >> (bit % 8)))
                        pixel(pen + glyph.xOffset + x, baseline + glyph.yOffset + y, item.color);
                }
            }
            pen += glyph.xAdvance;
        }
    }

    Bytes pixels_;
};

void appendBe32(Bytes& bytes, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) bytes.push_back(value >> shift);
}

void appendChunk(Bytes& png, std::string_view name, const Bytes& data) {
    appendBe32(png, static_cast<std::uint32_t>(data.size()));
    const auto start = png.size();
    png.insert(png.end(), name.begin(), name.end());
    png.insert(png.end(), data.begin(), data.end());
    std::uint32_t crc = 0xffffffff;
    for (auto i = start; i < png.size(); ++i) {
        crc ^= png[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
    appendBe32(png, ~crc);
}

Bytes storedDeflate(const Bytes& data) {
    Bytes stream{0x78, 0x01};
    std::uint32_t a = 1, b = 0;
    for (std::size_t offset = 0; offset < data.size();) {
        const auto length = static_cast<unsigned>(std::min<std::size_t>(65535, data.size() - offset));
        const auto end = offset + length;
        stream.push_back(end == data.size() ? 1 : 0);
        stream.push_back(length);
        stream.push_back(length >> 8);
        stream.push_back(~length);
        stream.push_back(~length >> 8);
        for (; offset < end; ++offset) {
            const auto byte = data[offset];
            stream.push_back(byte);
            a = (a + byte) % 65521;
            b = (b + a) % 65521;
        }
    }
    appendBe32(stream, (b << 16) | a);
    return stream;
}

bool writePng(const std::filesystem::path& path, const Raster& image) {
    Bytes png{137, 80, 78, 71, 13, 10, 26, 10};
    Bytes header;
    appendBe32(header, side);
    appendBe32(header, side);
    header.insert(header.end(), {8, 2, 0, 0, 0});
    appendChunk(png, "IHDR", header);
    appendChunk(png, "IDAT", storedDeflate(image.pixels()));
    appendChunk(png, "IEND", {});

    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(png.data()), png.size());
    output.close();
    return output.good();
}
}

int main(int argc, char** argv) {
    if (argc > 2) {
        std::cerr << "使い方  settings_snapshot [出力先]\n";
        return 1;
    }
    const std::filesystem::path output = argc == 2 ? argv[1] : "screenshots/settings";
    std::error_code error;
    std::filesystem::create_directories(output, error);
    if (error) {
        std::cerr << "出力先を作成できませんでした  " << output << '\n';
        return 1;
    }
    for (unsigned i = 0; i < settingsSnapshotCount; ++i) {
        SettingsScene scene;
        makeSettingsSnapshot(i, scene);
        Raster image;
        for (unsigned j = 0; j < scene.count; ++j) image.draw(scene.items[j]);
        const auto path = output / (std::string(settingsSnapshotNames[i]) + ".png");
        if (!writePng(path, image)) {
            std::cerr << "PNG を書き込めませんでした  " << path << '\n';
            return 1;
        }
    }
    std::cout << settingsSnapshotCount << " 枚の 466×466 PNG を出力しました  " << output << '\n';
}
