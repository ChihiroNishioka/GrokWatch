#include "grokwatch/wifi_switch.hpp"
#include <algorithm>

namespace grokwatch {
namespace {
constexpr Millis attemptMs = 15000;
constexpr Millis switchMs = 2 * attemptMs;
}

WifiAction WifiSwitch::start(unsigned slot, Millis now, unsigned ipGeneration) {
    if (busy() || slot == current_ || slot < 1 || slot > 3) return WifiAction::None;
    target_ = slot;
    ipGeneration_ = ipGeneration;
    start_ = now;
    retry_ = false;
    return WifiAction::Start;
}

WifiAction WifiSwitch::tick(Millis now, unsigned ipGeneration) {
    if (!busy()) return WifiAction::None;
    if (ipGeneration != ipGeneration_) {
        current_ = target_;
        target_ = 0;
        return WifiAction::Connected;
    }
    if (now - start_ >= switchMs) {
        target_ = 0;
        return WifiAction::Revert;
    }
    if (!retry_ && now - start_ >= attemptMs) {
        retry_ = true;
        return WifiAction::Retry;
    }
    return WifiAction::None;
}

Millis WifiSwitch::remaining(Millis now) const {
    return busy() ? std::max<Millis>(0, start_ + switchMs - now) : 0;
}

int signalBars(int rssi) {
    return 1 + (rssi >= -75) + (rssi >= -65) + (rssi >= -55);
}

NetworkRows savedNetworkRows(const NetworkNames& names, const ScanResult* scans, std::size_t count,
                             unsigned current) {
    NetworkRows rows;
    rows.reserve(names.size());
    for (unsigned i = 0; i < names.size(); ++i) {
        if (names[i].empty()) continue;
        int bars = 0;
        for (std::size_t j = 0; j < count; ++j)
            if (scans[j].name == names[i]) bars = std::max(bars, signalBars(scans[j].rssi));
        rows.push_back({i + 1, names[i], current == i + 1, bars});
    }
    return rows;
}
}
