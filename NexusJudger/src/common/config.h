#pragma once

#include <string>
#include <memory>
#include <iostream>
#include <vector>
#include "../utils/toml.hpp" // 确保你的文件名正确

namespace oj {

struct DatabaseConfig {
    std::string host;
    int port;
    std::string user;
    std::string password;
    std::string dbname;
    int pool_size;
};

struct RabbitMqConfig {
    std::string host;
    int port;
    std::string user;
    std::string password;
    std::string queue_name;
    std::string exchange_name;
    std::string routing_key;
    int prefetch_count;
    std::string dead_letter_exchange_name;
    std::string dead_letter_queue_name;
    std::string dead_letter_routing_key;
    std::string retry_exchange_name;
    std::string retry_queue_name;
    std::string retry_routing_key;
    int retry_base_delay_ms;
    int retry_max_delay_ms;
    int reconnect_initial_delay_ms;
    int reconnect_max_delay_ms;
    int max_retries;
    std::vector<std::string> retryable_statuses;
};

struct RedisConfig {
    std::string host;
    int port;
    std::string password;
    std::string stats_prefix;
    int report_interval_sec;
    int stats_ttl_sec;
};

struct JudgerConfig {
    std::string node_id;
    std::string work_dir;
    int compute_threads;
    int io_threads;
};

class ConfigManager {
public:
    static ConfigManager& getInstance() {
        static ConfigManager instance;
        return instance;
    }

    bool load(const std::string& config_path);

    // 获取各个部分的引用
    const DatabaseConfig& db() const { return db_; }
    const RabbitMqConfig& mq() const { return mq_; }
    const RedisConfig& redis() const { return redis_; }
    const JudgerConfig& judger() const { return judger_; }

private:
    ConfigManager() = default;
    
    DatabaseConfig db_;
    RabbitMqConfig mq_;
    RedisConfig redis_;
    JudgerConfig judger_;
};

} // namespace oj
