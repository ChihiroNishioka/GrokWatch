#include "gw_test.hpp"
#include "grokwatch/config.hpp"
#include "grokwatch/link_supervisor.hpp"
using namespace grokwatch;

TEST(config_required_values_and_default_port) {
    Config config{"wifi", "", "gateway", 8765, std::string(32, 'x')};
    CHECK_EQ(Config{}.port, 8765);
    CHECK(!Config{}.ready());
    CHECK(config.ready());
    config.token.resize(31);
    CHECK(!config.ready());
}

TEST(config_limits_gateway_connections_to_enabled_networks) {
    Config config{"ExampleNet", "", "gateway", 8765, std::string(32, 'x')};
    config.extraWifi = {{{"ExampleGuest", ""}, {"ExampleOther", ""}}};
    CHECK(config.wifiHasGateway(1));
    CHECK(!config.wifiHasGateway(2));
    CHECK(!config.wifiHasGateway(3));
    CHECK(!config.wifiHasGateway(0));
    CHECK(!config.wifiHasGateway(4));

    config.wifiGateways = {false, false, true};
    CHECK(!config.wifiHasGateway(1));
    CHECK(config.wifiHasGateway(3));
    config.extraWifi[0].ssid.clear();
    config.wifiGateways[1] = true;
    CHECK(!config.wifiHasGateway(2));

    LinkSupervisor link;
    link.wifi(config.wifiHasGateway(3), 0);
    CHECK_EQ(link.tick(0, 0.5), LinkAction::Connect);
    CHECK_EQ(link.opened(1), LinkAction::Hello);
    CHECK_EQ(link.authenticated(2), LinkAction::Ready);
    CHECK_EQ(link.wifi(config.wifiHasGateway(2), 3), LinkAction::Disconnect);
    CHECK(!link.ready());
    CHECK_EQ(link.tick(60000, 0.5), LinkAction::None);
    link.wifi(config.wifiHasGateway(3), 60001);
    CHECK_EQ(link.tick(60001, 0.5), LinkAction::Connect);
}
