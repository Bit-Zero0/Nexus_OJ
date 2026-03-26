#pragma once

#include <cstddef>
#include <string>

namespace nexus_gate {

struct RabbitMqConfig {
    std::string host;
    int port = 5672;
    std::string user;
    std::string password;
    std::string queue_name;
    std::string exchange_name;
    std::string routing_key;
    std::string fast_queue_name;
    std::string normal_queue_name;
    std::string heavy_queue_name;
    std::string fast_routing_key;
    std::string normal_routing_key;
    std::string heavy_routing_key;
};

struct RedisConfig {
    std::string host;
    int port = 6379;
    std::string password;
    std::string stats_prefix;
    std::string pubsub_pattern;
    int stats_scan_count = 100;
    int stats_stale_after_sec = 15;
};

struct GateConfig {
    std::string env = "dev";
    std::string host = "0.0.0.0";
    int port = 8848;
    int threads = 4;
    std::string auth_token;
    bool enable_auth = true;
    int requests_per_minute = 60;
    size_t ws_message_buffer_size = 65536;
    size_t ws_max_subscriptions = 32;
    int ws_heartbeat_interval_sec = 30;
};

struct RoutingConfig {
    size_t fast_max_mem_limit_mb = 256;
    size_t fast_max_time_limit_sec = 2;
    size_t heavy_min_mem_limit_mb = 512;
    size_t heavy_min_time_limit_sec = 5;
    bool fallback_to_normal_when_unavailable = true;
};

struct ProblemConfig {
    std::string storage_dir = "./data/problems";
};

struct PostgresConfig {
    bool enable = false;
    std::string host = "127.0.0.1";
    int port = 5432;
    std::string user = "postgres";
    std::string password;
    std::string database = "postgres";
    std::string schema = "nexus_oj";
};

class ConfigManager {
public:
    static ConfigManager& instance();

    bool load(const std::string& config_path);

    const RabbitMqConfig& rabbitmq() const { return rabbitmq_; }
    const RedisConfig& redis() const { return redis_; }
    const GateConfig& gate() const { return gate_; }
    const RoutingConfig& routing() const { return routing_; }
    const ProblemConfig& problem() const { return problem_; }
    const PostgresConfig& postgres() const { return postgres_; }

private:
    RabbitMqConfig rabbitmq_;
    RedisConfig redis_;
    GateConfig gate_;
    RoutingConfig routing_;
    ProblemConfig problem_;
    PostgresConfig postgres_;
};

}  // namespace nexus_gate
