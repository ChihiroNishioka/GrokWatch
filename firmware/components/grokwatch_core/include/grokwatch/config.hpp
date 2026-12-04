#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <string>

namespace grokwatch {

struct WifiCredentials {
    std::string ssid;
    std::string password;
};

struct Config {
    std::string ssid;
    std::string password;
    std::string host;
    std::uint16_t port = 8765;
    std::string token;
    bool wakeWord = false;
    std::array<WifiCredentials, 2> extraWifi{};
    std::array<bool, 3> wifiGateways{true, false, false};

    std::string_view wifiName(unsigned slot) const {
        return slot == 1 ? ssid : extraWifi[slot - 2].ssid;
    }
    std::string_view wifiPassword(unsigned slot) const {
        return slot == 1 ? password : extraWifi[slot - 2].password;
    }
    bool wifiHasGateway(unsigned slot) const {
        return slot >= 1 && slot <= wifiGateways.size() && wifiGateways[slot - 1] && !wifiName(slot).empty();
    }

    bool ready() const {
        return !ssid.empty() && !host.empty() && port != 0 && token.size() >= 32;
    }
};

}
