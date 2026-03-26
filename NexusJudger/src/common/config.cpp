#include "config.h"

namespace oj {

bool ConfigManager::load(const std::string& config_path) {
    try {
        auto config = toml::parse_file(config_path);

        // 1. Database
        db_.host = config["database"]["host"].value_or("127.0.0.1");
        db_.port = config["database"]["port"].value_or(5432);
        db_.user = config["database"]["user"].value_or("");
        db_.password = config["database"]["password"].value_or("");
        db_.dbname = config["database"]["dbname"].value_or("nexus_oj");
        db_.pool_size = config["database"]["pool_size"].value_or(10);

        // 2. RabbitMQ
        mq_.host = config["rabbitmq"]["host"].value_or("127.0.0.1");
        mq_.port = config["rabbitmq"]["port"].value_or(5672);
        mq_.user = config["rabbitmq"]["user"].value_or("guest");
        mq_.password = config["rabbitmq"]["password"].value_or("guest");
        mq_.queue_name = config["rabbitmq"]["queue_name"].value_or("judge_tasks");
        mq_.exchange_name = config["rabbitmq"]["exchange_name"].value_or("nexus_exchange");
        mq_.routing_key = config["rabbitmq"]["routing_key"].value_or(mq_.queue_name);
        mq_.prefetch_count = config["rabbitmq"]["prefetch_count"].value_or(4);
        mq_.dead_letter_exchange_name = config["rabbitmq"]["dead_letter_exchange_name"].value_or("nexus_judge_dlx");
        mq_.dead_letter_queue_name = config["rabbitmq"]["dead_letter_queue_name"].value_or("judge_tasks_dead");
        mq_.dead_letter_routing_key =
            config["rabbitmq"]["dead_letter_routing_key"].value_or(mq_.dead_letter_queue_name);
        mq_.retry_exchange_name = config["rabbitmq"]["retry_exchange_name"].value_or("nexus_judge_retry");
        mq_.retry_queue_name = config["rabbitmq"]["retry_queue_name"].value_or("judge_tasks_retry");
        mq_.retry_routing_key = config["rabbitmq"]["retry_routing_key"].value_or(mq_.retry_queue_name);
        mq_.retry_base_delay_ms = config["rabbitmq"]["retry_base_delay_ms"].value_or(1000);
        mq_.retry_max_delay_ms = config["rabbitmq"]["retry_max_delay_ms"].value_or(30000);
        mq_.reconnect_initial_delay_ms =
            config["rabbitmq"]["reconnect_initial_delay_ms"].value_or(1000);
        mq_.reconnect_max_delay_ms =
            config["rabbitmq"]["reconnect_max_delay_ms"].value_or(30000);
        mq_.max_retries = config["rabbitmq"]["max_retries"].value_or(3);
        mq_.retryable_statuses.clear();
        if (const auto retryable = config["rabbitmq"]["retryable_statuses"].as_array()) {
            for (const auto& item : *retryable) {
                if (const auto value = item.value<std::string>()) {
                    mq_.retryable_statuses.push_back(*value);
                }
            }
        }
        if (mq_.retryable_statuses.empty()) {
            mq_.retryable_statuses.push_back("internal_error");
        }

        // 3. Redis
        redis_.host = config["redis"]["host"].value_or("127.0.0.1");
        redis_.port = config["redis"]["port"].value_or(6379);
        redis_.password = config["redis"]["password"].value_or("");
        redis_.stats_prefix = config["redis"]["stats_prefix"].value_or("judger:stats:");
        redis_.report_interval_sec = config["redis"]["report_interval_sec"].value_or(5);
        redis_.stats_ttl_sec = config["redis"]["stats_ttl_sec"].value_or(15);

        // 4. Judger
        judger_.node_id = config["judger"]["node_id"].value_or("unknown-node");
        judger_.work_dir = config["judger"]["work_dir"].value_or("/tmp/nexus_judger");
        judger_.compute_threads = config["judger"]["compute_threads"].value_or(4);
        judger_.io_threads = config["judger"]["io_threads"].value_or(8);

        return true;
    } catch (const toml::parse_error& err) {
        std::cerr << "Config Parsing failed:\n" << err << std::endl;
        return false;
    }
}

} // namespace oj
