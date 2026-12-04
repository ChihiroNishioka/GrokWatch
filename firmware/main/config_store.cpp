#include "config_store.hpp"
#include "sdkconfig.h"

namespace gwapp {

grokwatch::Config readConfig() {
    grokwatch::Config config{CONFIG_GROKWATCH_WIFI_SSID, CONFIG_GROKWATCH_WIFI_PASSWORD,
                             CONFIG_GROKWATCH_GATEWAY_HOST, CONFIG_GROKWATCH_GATEWAY_PORT,
                             CONFIG_GROKWATCH_DEVICE_TOKEN};
    config.extraWifi = {{{CONFIG_GROKWATCH_WIFI2_SSID, CONFIG_GROKWATCH_WIFI2_PASSWORD},
                         {CONFIG_GROKWATCH_WIFI3_SSID, CONFIG_GROKWATCH_WIFI3_PASSWORD}}};
#ifdef CONFIG_GROKWATCH_WAKE_WORD
    config.wakeWord = true;
#endif
    return config;
}

}
