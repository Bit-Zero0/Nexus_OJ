#include "common/config.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>

#include "utils/toml.hpp"

namespace nexus_gate {

namespace {

using Table = toml::table;

std::optional<Table> try_parse_file(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        return std::nullopt;
    }
    return toml::parse_file(path.string());
}

std::string env_or_default(const char* key, const std::string& fallback) {
    const char* value = std::getenv(key);
    return value == nullptr ? fallback : std::string(value);
}

bool parse_bool_env(const char* key, bool fallback) {
    const char* value = std::getenv(key);
    if (value == nullptr) {
        return fallback;
    }
    const std::string raw(value);
    return raw == "1" || raw == "true" || raw == "TRUE" || raw == "yes" || raw == "YES";
}

int parse_int_env(const char* key, int fallback) {
    const char* value = std::getenv(key);
    if (value == nullptr) {
        return fallback;
    }
    return std::stoi(value);
}

size_t parse_size_env(const char* key, size_t fallback) {
    const char* value = std::getenv(key);
    if (value == nullptr) {
        return fallback;
    }
    return static_cast<size_t>(std::stoull(value));
}

template <typename T>
T layered_value(const Table& base,
                const std::optional<Table>& env_override,
                const std::string& section,
                const std::string& key,
                T fallback) {
    if (env_override.has_value()) {
        if (auto value = (*env_override)[section][key].value<T>()) {
            return *value;
        }
    }
    if (auto value = base[section][key].value<T>()) {
        return *value;
    }
    return fallback;
}

}  // namespace

ConfigManager& ConfigManager::instance() {
    static ConfigManager instance;
    return instance;
}

bool ConfigManager::load(const std::string& config_path) {
    try {
        const std::filesystem::path path(config_path);
        const std::string env_name = env_or_default("NEXUSGATE_ENV", "dev");
        gate_.env = env_name;

        Table base_config;
        std::optional<Table> env_config;
        if (std::filesystem::is_directory(path)) {
            const auto base_path = path / "base.toml";
            const auto env_path = path / (env_name + ".toml");
            base_config = toml::parse_file(base_path.string());
            env_config = try_parse_file(env_path);
        } else {
            base_config = toml::parse_file(path.string());
            const auto env_path =
                path.parent_path() / (path.stem().string() + "." + env_name + path.extension().string());
            env_config = try_parse_file(env_path);
        }

        rabbitmq_.host = env_or_default(
            "NEXUSGATE_RABBITMQ_HOST",
            layered_value<std::string>(base_config, env_config, "rabbitmq", "host", "127.0.0.1"));
        rabbitmq_.port =
            parse_int_env("NEXUSGATE_RABBITMQ_PORT",
                          layered_value<int64_t>(base_config, env_config, "rabbitmq", "port", 5672));
        rabbitmq_.user = env_or_default(
            "NEXUSGATE_RABBITMQ_USER",
            layered_value<std::string>(base_config, env_config, "rabbitmq", "user", "guest"));
        rabbitmq_.password = env_or_default(
            "NEXUSGATE_RABBITMQ_PASSWORD",
            layered_value<std::string>(base_config, env_config, "rabbitmq", "password", "guest"));
        rabbitmq_.queue_name = layered_value<std::string>(base_config, env_config, "rabbitmq", "queue_name", "judge_tasks");
        rabbitmq_.exchange_name =
            layered_value<std::string>(base_config, env_config, "rabbitmq", "exchange_name", "nexus_exchange");
        rabbitmq_.routing_key =
            layered_value<std::string>(base_config, env_config, "rabbitmq", "routing_key", rabbitmq_.queue_name);
        rabbitmq_.fast_queue_name =
            layered_value<std::string>(base_config, env_config, "rabbitmq", "fast_queue_name", "judge_tasks_fast");
        rabbitmq_.normal_queue_name =
            layered_value<std::string>(base_config, env_config, "rabbitmq", "normal_queue_name", "judge_tasks");
        rabbitmq_.heavy_queue_name =
            layered_value<std::string>(base_config, env_config, "rabbitmq", "heavy_queue_name", "judge_tasks_heavy");
        rabbitmq_.fast_routing_key = layered_value<std::string>(
            base_config, env_config, "rabbitmq", "fast_routing_key", rabbitmq_.fast_queue_name);
        rabbitmq_.normal_routing_key = layered_value<std::string>(
            base_config, env_config, "rabbitmq", "normal_routing_key", rabbitmq_.normal_queue_name);
        rabbitmq_.heavy_routing_key = layered_value<std::string>(
            base_config, env_config, "rabbitmq", "heavy_routing_key", rabbitmq_.heavy_queue_name);

        redis_.host = env_or_default(
            "NEXUSGATE_REDIS_HOST",
            layered_value<std::string>(base_config, env_config, "redis", "host", "127.0.0.1"));
        redis_.port =
            parse_int_env("NEXUSGATE_REDIS_PORT",
                          layered_value<int64_t>(base_config, env_config, "redis", "port", 6379));
        redis_.password = env_or_default(
            "NEXUSGATE_REDIS_PASSWORD",
            layered_value<std::string>(base_config, env_config, "redis", "password", ""));
        redis_.stats_prefix =
            layered_value<std::string>(base_config, env_config, "redis", "stats_prefix", "judger:stats:");
        redis_.pubsub_pattern = layered_value<std::string>(
            base_config, env_config, "redis", "pubsub_pattern", "submission_updates:*");
        redis_.stats_scan_count =
            layered_value<int64_t>(base_config, env_config, "redis", "stats_scan_count", 100);
        redis_.stats_stale_after_sec =
            layered_value<int64_t>(base_config, env_config, "redis", "stats_stale_after_sec", 15);

        gate_.host = env_or_default(
            "NEXUSGATE_GATE_HOST",
            layered_value<std::string>(base_config, env_config, "gate", "host", "0.0.0.0"));
        gate_.port =
            parse_int_env("NEXUSGATE_GATE_PORT",
                          layered_value<int64_t>(base_config, env_config, "gate", "port", 8848));
        gate_.threads =
            parse_int_env("NEXUSGATE_GATE_THREADS",
                          layered_value<int64_t>(base_config, env_config, "gate", "threads", 4));
        gate_.auth_token = env_or_default(
            "NEXUSGATE_GATE_AUTH_TOKEN",
            layered_value<std::string>(base_config, env_config, "gate", "auth_token", ""));
        gate_.enable_auth = parse_bool_env(
            "NEXUSGATE_GATE_ENABLE_AUTH",
            layered_value<bool>(base_config, env_config, "gate", "enable_auth", true));
        gate_.requests_per_minute =
            parse_int_env("NEXUSGATE_GATE_REQUESTS_PER_MINUTE",
                          layered_value<int64_t>(base_config, env_config, "gate", "requests_per_minute", 60));
        gate_.ws_message_buffer_size = parse_size_env(
            "NEXUSGATE_GATE_WS_MESSAGE_BUFFER_SIZE",
            layered_value<int64_t>(base_config, env_config, "gate", "ws_message_buffer_size", 65536));
        gate_.ws_max_subscriptions = parse_size_env(
            "NEXUSGATE_GATE_WS_MAX_SUBSCRIPTIONS",
            layered_value<int64_t>(base_config, env_config, "gate", "ws_max_subscriptions", 32));
        gate_.ws_heartbeat_interval_sec =
            parse_int_env("NEXUSGATE_GATE_WS_HEARTBEAT_INTERVAL_SEC",
                          layered_value<int64_t>(base_config, env_config, "gate", "ws_heartbeat_interval_sec", 30));

        routing_.fast_max_mem_limit_mb =
            layered_value<int64_t>(base_config, env_config, "routing", "fast_max_mem_limit_mb", 256);
        routing_.fast_max_time_limit_sec =
            layered_value<int64_t>(base_config, env_config, "routing", "fast_max_time_limit_sec", 2);
        routing_.heavy_min_mem_limit_mb =
            layered_value<int64_t>(base_config, env_config, "routing", "heavy_min_mem_limit_mb", 512);
        routing_.heavy_min_time_limit_sec =
            layered_value<int64_t>(base_config, env_config, "routing", "heavy_min_time_limit_sec", 5);
        routing_.fallback_to_normal_when_unavailable = layered_value<bool>(
            base_config, env_config, "routing", "fallback_to_normal_when_unavailable", true);

        problem_.storage_dir = env_or_default(
            "NEXUSGATE_PROBLEM_STORAGE_DIR",
            layered_value<std::string>(base_config, env_config, "problem", "storage_dir", "./data/problems"));

        postgres_.enable = parse_bool_env(
            "NEXUSGATE_POSTGRES_ENABLE",
            layered_value<bool>(base_config, env_config, "postgres", "enable", false));
        postgres_.host = env_or_default(
            "NEXUSGATE_POSTGRES_HOST",
            layered_value<std::string>(base_config, env_config, "postgres", "host", "127.0.0.1"));
        postgres_.port =
            parse_int_env("NEXUSGATE_POSTGRES_PORT",
                          layered_value<int64_t>(base_config, env_config, "postgres", "port", 5432));
        postgres_.user = env_or_default(
            "NEXUSGATE_POSTGRES_USER",
            layered_value<std::string>(base_config, env_config, "postgres", "user", "postgres"));
        postgres_.password = env_or_default(
            "NEXUSGATE_POSTGRES_PASSWORD",
            layered_value<std::string>(base_config, env_config, "postgres", "password", ""));
        postgres_.database = env_or_default(
            "NEXUSGATE_POSTGRES_DATABASE",
            layered_value<std::string>(base_config, env_config, "postgres", "database", "postgres"));
        postgres_.schema = env_or_default(
            "NEXUSGATE_POSTGRES_SCHEMA",
            layered_value<std::string>(base_config, env_config, "postgres", "schema", "nexus_oj"));

        return true;
    } catch (const toml::parse_error& err) {
        std::cerr << "[NexusGate] Failed to parse config: " << err << std::endl;
        return false;
    }
}

}  // namespace nexus_gate
