#pragma once
#include "grokwatch/settings_store.hpp"

namespace gwapp {
struct LoadedSettings {
    grokwatch::SettingsValues values;
    bool saving = false;
};

LoadedSettings loadSettings();
bool writeSettings(std::uint32_t word);
}
