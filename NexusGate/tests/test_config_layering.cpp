#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

#include "common/config.h"

namespace {

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream out(path);
    out << content;
}

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

}  // namespace

int main() {
    const auto temp_dir = std::filesystem::temp_directory_path() / "nexusgate_config_test";
    std::filesystem::create_directories(temp_dir);

    write_file(temp_dir / "base.toml",
               R"([rabbitmq]
host = "127.0.0.1"
port = 5672
user = "guest"
password = "guest"
queue_name = "judge_tasks"
exchange_name = "nexus_exchange"
routing_key = "judge_tasks"
fast_queue_name = "judge_tasks_fast"
normal_queue_name = "judge_tasks"
heavy_queue_name = "judge_tasks_heavy"
fast_routing_key = "judge_tasks_fast"
normal_routing_key = "judge_tasks"
heavy_routing_key = "judge_tasks_heavy"

[redis]
host = "127.0.0.1"
port = 6379
password = ""
stats_prefix = "judger:stats:"
pubsub_pattern = "submission_updates:*"
stats_scan_count = 100
stats_stale_after_sec = 15

[gate]
host = "0.0.0.0"
port = 8848
threads = 4
auth_token = "base-token"
enable_auth = true
requests_per_minute = 60
ws_message_buffer_size = 65536
ws_max_subscriptions = 32
ws_heartbeat_interval_sec = 30

[routing]
fast_max_mem_limit_mb = 256
fast_max_time_limit_sec = 2
heavy_min_mem_limit_mb = 512
heavy_min_time_limit_sec = 5
fallback_to_normal_when_unavailable = true
)");

    write_file(temp_dir / "test.toml",
               R"([gate]
port = 18848
threads = 1
enable_auth = false

[redis]
stats_stale_after_sec = 5
)");

    setenv("NEXUSGATE_ENV", "test", 1);
    setenv("NEXUSGATE_GATE_PORT", "29999", 1);

    auto& config = nexus_gate::ConfigManager::instance();
    expect(config.load(temp_dir.string()), "config layering load should succeed");
    expect(config.gate().env == "test", "env should be loaded from NEXUSGATE_ENV");
    expect(config.gate().port == 29999, "env var should override layered file value");
    expect(config.gate().threads == 1, "env specific file should override base file");
    expect(!config.gate().enable_auth, "test config should override base enable_auth");
    expect(config.redis().stats_stale_after_sec == 5, "redis test override should apply");

    unsetenv("NEXUSGATE_GATE_PORT");
    unsetenv("NEXUSGATE_ENV");

    std::cout << "config layering tests passed" << std::endl;
    return 0;
}
