#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>
#include "grokwatch/clock.hpp"

namespace grokwatch {
enum class WifiAction { None, Start, Retry, Connected, Revert };
class WifiSwitch {
public:
    explicit WifiSwitch(unsigned current) : current_(current) {}
    WifiAction start(unsigned slot, Millis now, unsigned ipGeneration);
    WifiAction tick(Millis now, unsigned ipGeneration);
    bool busy() const { return target_ != 0; }
    unsigned current() const { return current_; }
    unsigned attempt() const { return retry_ ? 2 : 1; }
    Millis remaining(Millis now) const;

private:
    unsigned current_;
    unsigned target_ = 0;
    unsigned ipGeneration_ = 0;
    Millis start_ = 0;
    bool retry_ = false;
};

using NetworkNames = std::array<std::string_view, 3>;
struct ScanResult {
    std::string_view name;
    int rssi;
};
struct NetworkRow {
    unsigned slot;
    std::string_view name;
    bool current;
    int bars;
};
using NetworkRows = std::vector<NetworkRow>;

int signalBars(int rssi);
NetworkRows savedNetworkRows(const NetworkNames& names, const ScanResult* scans, std::size_t count,
                             unsigned current);
inline NetworkRows savedNetworkRows(const NetworkNames& names, const std::vector<ScanResult>& scans,
                                    unsigned current) {
    return savedNetworkRows(names, scans.data(), scans.size(), current);
}
}
