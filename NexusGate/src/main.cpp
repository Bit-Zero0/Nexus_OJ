#include <iostream>

#include <drogon/drogon.h>

#include "common/app_context.h"
#include "common/config.h"

int main(int argc, char* argv[]) {
    const std::string config_path = argc > 1 ? argv[1] : "config";
    if (!nexus_gate::ConfigManager::instance().load(config_path)) {
        return 1;
    }

    nexus_gate::AppContext::init();
    auto& ctx = nexus_gate::AppContext::instance();
    ctx.redis_bridge().start();

    const auto& gate = nexus_gate::ConfigManager::instance().gate();
    std::cout << "[NexusGate] Environment: " << gate.env << std::endl;
    std::cout << "[NexusGate] Listening on " << gate.host << ":" << gate.port << std::endl;

    drogon::app()
        .addListener(gate.host, gate.port)
        .setThreadNum(gate.threads)
        .setClientMaxWebSocketMessageSize(gate.ws_message_buffer_size)
        .run();

    return 0;
}
