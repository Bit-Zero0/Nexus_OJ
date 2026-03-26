#include "rabbitmq_consumer.h"
#include "../common/json_serializer.h"
#include "../common/config.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <limits>
#include <algorithm>
#include <cctype>

namespace oj {

namespace {

std::string normalize_status_name(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        if (ch == '-' || ch == ' ') {
            return '_';
        }
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::optional<JudgeStatus> parse_judge_status_name(const std::string& name) {
    const auto normalized = normalize_status_name(name);
    if (normalized == "pending") return JudgeStatus::Pending;
    if (normalized == "judging") return JudgeStatus::Judging;
    if (normalized == "accepted") return JudgeStatus::Accepted;
    if (normalized == "wrong_answer") return JudgeStatus::WrongAnswer;
    if (normalized == "time_limit_exceeded") return JudgeStatus::TimeLimitExceeded;
    if (normalized == "memory_limit_exceeded") return JudgeStatus::MemoryLimitExceeded;
    if (normalized == "runtime_error") return JudgeStatus::RuntimeError;
    if (normalized == "compilation_error") return JudgeStatus::CompilationError;
    if (normalized == "internal_error") return JudgeStatus::InternalError;
    if (normalized == "dangerous_syscall") return JudgeStatus::DangerousSyscall;
    return std::nullopt;
}

}  // namespace

RabbitmqConsumer::RabbitmqConsumer(ExecutionManager& exec_manager)
    : exec_manager_(exec_manager), running_(false) {
    const auto& mq_conf = ConfigManager::getInstance().mq();
    host_ = mq_conf.host;
    port_ = mq_conf.port;
    user_ = mq_conf.user;
    password_ = mq_conf.password;
    queue_name_ = mq_conf.queue_name;
    exchange_name_ = mq_conf.exchange_name;
    routing_key_ = mq_conf.routing_key;
    dead_letter_exchange_name_ = mq_conf.dead_letter_exchange_name;
    dead_letter_queue_name_ = mq_conf.dead_letter_queue_name;
    dead_letter_routing_key_ = mq_conf.dead_letter_routing_key;
    retry_exchange_name_ = mq_conf.retry_exchange_name;
    retry_queue_name_ = mq_conf.retry_queue_name;
    retry_routing_key_ = mq_conf.retry_routing_key;
    retry_base_delay_ms_ = mq_conf.retry_base_delay_ms;
    retry_max_delay_ms_ = mq_conf.retry_max_delay_ms;
    reconnect_initial_delay_ms_ = mq_conf.reconnect_initial_delay_ms;
    reconnect_max_delay_ms_ = mq_conf.reconnect_max_delay_ms;
    max_retries_ = mq_conf.max_retries;
    for (const auto& status_name : mq_conf.retryable_statuses) {
        if (const auto status = parse_judge_status_name(status_name)) {
            retryable_statuses_.insert(static_cast<int>(*status));
        }
    }
    if (retryable_statuses_.empty()) {
        retryable_statuses_.insert(static_cast<int>(JudgeStatus::InternalError));
    }
}

RabbitmqConsumer::~RabbitmqConsumer() {
    stop();
    join();
}

bool RabbitmqConsumer::start() {
    if (running_) return true;
    fatal_error_ = false;
    if (!connect_and_start_consumer()) {
        cleanup_connection();
        return false;
    }

    running_ = true;
    worker_thread_ = std::thread([this]() { run(); });
    std::cout << "[MQ] Started consuming from queue: " << queue_name_ << std::endl;
    return true;
}

void RabbitmqConsumer::stop() {
    if (!running_) return;
    running_ = false;
}

void RabbitmqConsumer::join() {
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

bool RabbitmqConsumer::has_fatal_error() const {
    return fatal_error_.load();
}

void RabbitmqConsumer::run() {
    int reconnect_attempt = 0;
    while (running_ || in_flight_tasks_.load() > 0 || has_pending_outcomes()) {
        drain_pending_outcomes();

        if (!running_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        if (!connected_) {
            const auto delay_ms = compute_reconnect_delay_ms(reconnect_attempt++);
            std::cerr << "[MQ] Consumer disconnected, retrying connection in "
                      << delay_ms << "ms" << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
            if (!running_) {
                continue;
            }
            if (connect_and_start_consumer()) {
                reconnect_attempt = 0;
                std::cout << "[MQ] Reconnected to RabbitMQ." << std::endl;
            }
            continue;
        }

        amqp_rpc_reply_t res;
        amqp_envelope_t envelope;

        amqp_maybe_release_buffers(conn_);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        res = amqp_consume_message(conn_, &envelope, &timeout, 0);

        if (AMQP_RESPONSE_NORMAL == res.reply_type) {
            handle_message(envelope);
            amqp_destroy_envelope(&envelope);
        } else if (AMQP_RESPONSE_LIBRARY_EXCEPTION == res.reply_type && AMQP_STATUS_TIMEOUT == res.library_error) {
            continue;
        } else {
            std::cerr << "[MQ] Connection error, attempting reconnect" << std::endl;
            cleanup_connection();
            connection_generation_.fetch_add(1);
            reconnect_attempt = 0;
            continue;
        }
    }

    drain_pending_outcomes();

    cleanup_connection();
    std::cout << "[MQ] Consumer stopped safely." << std::endl;
}

void RabbitmqConsumer::handle_message(amqp_envelope_t& envelope) {
    std::string body((char*)envelope.message.body.bytes, envelope.message.body.len);
    
    try {
        json j = json::parse(body);
        JudgeTask task;
        from_json(j, task);

        std::cout << "[MQ] Received task: " << task.submission_id << std::endl;

        // 提交到执行管理器，完成后由 MQ 线程统一 Ack / Requeue / Dead-letter
        in_flight_tasks_.fetch_add(1);
        const auto generation = connection_generation_.load();
        exec_manager_.submitTask(
            task,
            [this, delivery_tag = envelope.delivery_tag, generation, body, task](const JudgeTask&, const JudgeReport& report) {
                queue_outcome(delivery_tag, generation, body, task, report);
            });
        
    } catch (const std::exception& e) {
        std::cerr << "[MQ] Failed to process message: " << e.what() << std::endl;
        const int retry_count = extract_retry_count(body);
        if (!dead_letter(
                PendingOutcome{envelope.delivery_tag, connection_generation_.load(), body, {}, {}},
                e.what(),
                retry_count)) {
            amqp_basic_reject(conn_, 1, envelope.delivery_tag, 0);
        } else {
            amqp_basic_ack(conn_, 1, envelope.delivery_tag, 0);
        }
    }
}

void RabbitmqConsumer::queue_outcome(uint64_t delivery_tag,
                                     uint64_t connection_generation,
                                     std::string body,
                                     const JudgeTask& task,
                                     const JudgeReport& report) {
    std::lock_guard<std::mutex> lock(outcomes_mutex_);
    pending_outcomes_.push(PendingOutcome{delivery_tag, connection_generation, std::move(body), task, report});
    in_flight_tasks_.fetch_sub(1);
}

bool RabbitmqConsumer::connect_and_start_consumer() {
    cleanup_connection();

    conn_ = amqp_new_connection();
    amqp_socket_t* socket = amqp_tcp_socket_new(conn_);
    if (!socket) {
        std::cerr << "[MQ] Failed to create TCP socket" << std::endl;
        cleanup_connection();
        return false;
    }

    if (amqp_socket_open(socket, host_.c_str(), port_)) {
        std::cerr << "[MQ] Failed to open TCP socket to " << host_ << ":" << port_ << std::endl;
        cleanup_connection();
        return false;
    }

    const amqp_rpc_reply_t login_reply =
        amqp_login(conn_, "/", 0, 131072, 0, AMQP_SASL_METHOD_PLAIN, user_.c_str(), password_.c_str());
    if (login_reply.reply_type != AMQP_RESPONSE_NORMAL) {
        std::cerr << "[MQ] Failed to login to RabbitMQ" << std::endl;
        cleanup_connection();
        return false;
    }

    amqp_channel_open(conn_, 1);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        std::cerr << "[MQ] Failed to open channel" << std::endl;
        cleanup_connection();
        return false;
    }

    const auto& mq_conf = ConfigManager::getInstance().mq();
    amqp_basic_qos(conn_, 1, 0, mq_conf.prefetch_count, 0);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        std::cerr << "[MQ] Failed to set QoS" << std::endl;
        cleanup_connection();
        return false;
    }

    if (!declare_topology()) {
        std::cerr << "[MQ] Failed to declare topology" << std::endl;
        cleanup_connection();
        return false;
    }

    amqp_basic_consume(conn_, 1, amqp_cstring_bytes(queue_name_.c_str()), amqp_empty_bytes, 0, 0, 0, amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        std::cerr << "[MQ] Failed to start consuming from queue: " << queue_name_ << std::endl;
        cleanup_connection();
        return false;
    }

    connected_ = true;
    connection_generation_.fetch_add(1);
    return true;
}

void RabbitmqConsumer::cleanup_connection() {
    const bool was_connected = connected_.exchange(false);
    if (!conn_) {
        return;
    }
    if (was_connected) {
        amqp_channel_close(conn_, 1, AMQP_REPLY_SUCCESS);
        amqp_connection_close(conn_, AMQP_REPLY_SUCCESS);
    }
    amqp_destroy_connection(conn_);
    conn_ = nullptr;
}

void RabbitmqConsumer::drain_pending_outcomes() {
    std::queue<PendingOutcome> local;
    {
        std::lock_guard<std::mutex> lock(outcomes_mutex_);
        std::swap(local, pending_outcomes_);
    }

    while (!local.empty()) {
        auto outcome = std::move(local.front());
        local.pop();

        if (outcome.connection_generation != connection_generation_.load() || !connected_) {
            continue;
        }

        const int retry_count = extract_retry_count(outcome.body);
        if (should_requeue(outcome.report) && retry_count < max_retries_) {
            const int next_retry_count = retry_count + 1;
            if (requeue_with_retry(outcome, next_retry_count)) {
                amqp_basic_ack(conn_, 1, outcome.delivery_tag, 0);
                std::cout << "[MQ] Requeued task " << outcome.task.submission_id
                          << " retry=" << next_retry_count << std::endl;
                continue;
            }
            std::cerr << "[MQ] Failed to requeue task " << outcome.task.submission_id << std::endl;
            amqp_basic_reject(conn_, 1, outcome.delivery_tag, 1);
            continue;
        }

        if (should_requeue(outcome.report) && retry_count >= max_retries_) {
            if (dead_letter(outcome, "max_retries_exceeded", retry_count)) {
                amqp_basic_ack(conn_, 1, outcome.delivery_tag, 0);
                std::cout << "[MQ] Dead-lettered task " << outcome.task.submission_id
                          << " after retries=" << retry_count << std::endl;
                continue;
            }
            std::cerr << "[MQ] Failed to dead-letter task " << outcome.task.submission_id << std::endl;
            amqp_basic_reject(conn_, 1, outcome.delivery_tag, 0);
            continue;
        }

        amqp_basic_ack(conn_, 1, outcome.delivery_tag, 0);
    }
}

bool RabbitmqConsumer::declare_topology() {
    amqp_exchange_declare(conn_,
                          1,
                          amqp_cstring_bytes(exchange_name_.c_str()),
                          amqp_cstring_bytes("direct"),
                          0,
                          1,
                          0,
                          0,
                          amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_exchange_declare(conn_,
                          1,
                          amqp_cstring_bytes(dead_letter_exchange_name_.c_str()),
                          amqp_cstring_bytes("direct"),
                          0,
                          1,
                          0,
                          0,
                          amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_exchange_declare(conn_,
                          1,
                          amqp_cstring_bytes(retry_exchange_name_.c_str()),
                          amqp_cstring_bytes("direct"),
                          0,
                          1,
                          0,
                          0,
                          amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_table_entry_t entries[2];
    entries[0].key = amqp_cstring_bytes("x-dead-letter-exchange");
    entries[0].value.kind = AMQP_FIELD_KIND_UTF8;
    entries[0].value.value.bytes = amqp_cstring_bytes(dead_letter_exchange_name_.c_str());

    entries[1].key = amqp_cstring_bytes("x-dead-letter-routing-key");
    entries[1].value.kind = AMQP_FIELD_KIND_UTF8;
    entries[1].value.value.bytes = amqp_cstring_bytes(dead_letter_routing_key_.c_str());

    amqp_table_t queue_args;
    queue_args.num_entries = 2;
    queue_args.entries = entries;

    amqp_queue_declare(conn_, 1, amqp_cstring_bytes(queue_name_.c_str()), 0, 1, 0, 0, queue_args);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_queue_bind(conn_,
                    1,
                    amqp_cstring_bytes(queue_name_.c_str()),
                    amqp_cstring_bytes(exchange_name_.c_str()),
                    amqp_cstring_bytes(routing_key_.c_str()),
                    amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_table_entry_t retry_entries[2];
    retry_entries[0].key = amqp_cstring_bytes("x-dead-letter-exchange");
    retry_entries[0].value.kind = AMQP_FIELD_KIND_UTF8;
    retry_entries[0].value.value.bytes = amqp_cstring_bytes(exchange_name_.c_str());

    retry_entries[1].key = amqp_cstring_bytes("x-dead-letter-routing-key");
    retry_entries[1].value.kind = AMQP_FIELD_KIND_UTF8;
    retry_entries[1].value.value.bytes = amqp_cstring_bytes(routing_key_.c_str());

    amqp_table_t retry_queue_args;
    retry_queue_args.num_entries = 2;
    retry_queue_args.entries = retry_entries;

    amqp_queue_declare(conn_, 1, amqp_cstring_bytes(retry_queue_name_.c_str()), 0, 1, 0, 0, retry_queue_args);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_queue_bind(conn_,
                    1,
                    amqp_cstring_bytes(retry_queue_name_.c_str()),
                    amqp_cstring_bytes(retry_exchange_name_.c_str()),
                    amqp_cstring_bytes(retry_routing_key_.c_str()),
                    amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_queue_declare(conn_, 1, amqp_cstring_bytes(dead_letter_queue_name_.c_str()), 0, 1, 0, 0, amqp_empty_table);
    if (amqp_get_rpc_reply(conn_).reply_type != AMQP_RESPONSE_NORMAL) {
        return false;
    }

    amqp_queue_bind(conn_,
                    1,
                    amqp_cstring_bytes(dead_letter_queue_name_.c_str()),
                    amqp_cstring_bytes(dead_letter_exchange_name_.c_str()),
                    amqp_cstring_bytes(dead_letter_routing_key_.c_str()),
                    amqp_empty_table);
    return amqp_get_rpc_reply(conn_).reply_type == AMQP_RESPONSE_NORMAL;
}

bool RabbitmqConsumer::publish_to_queue(const std::string& exchange,
                                        const std::string& routing_key,
                                        const std::string& body,
                                        int delay_ms) {
    amqp_basic_properties_t props;
    props._flags = AMQP_BASIC_CONTENT_TYPE_FLAG | AMQP_BASIC_DELIVERY_MODE_FLAG;
    props.content_type = amqp_cstring_bytes("application/json");
    props.delivery_mode = 2;  // persistent
    std::string expiration;
    if (delay_ms > 0) {
        expiration = std::to_string(delay_ms);
        props._flags |= AMQP_BASIC_EXPIRATION_FLAG;
        props.expiration = amqp_cstring_bytes(expiration.c_str());
    }

    const int status = amqp_basic_publish(conn_,
                                          1,
                                          amqp_cstring_bytes(exchange.c_str()),
                                          amqp_cstring_bytes(routing_key.c_str()),
                                          0,
                                          0,
                                          &props,
                                          amqp_cstring_bytes(body.c_str()));
    return status == AMQP_STATUS_OK;
}

bool RabbitmqConsumer::requeue_with_retry(const PendingOutcome& outcome, int next_retry_count) {
    json payload = json::parse(outcome.body);
    payload["retry_count"] = next_retry_count;
    payload["last_retry_reason"] = "judger_internal_error";
    payload["next_retry_delay_ms"] = compute_retry_delay_ms(next_retry_count);
    return publish_to_queue(
        retry_exchange_name_, retry_routing_key_, payload.dump(), compute_retry_delay_ms(next_retry_count));
}

bool RabbitmqConsumer::dead_letter(const PendingOutcome& outcome, const std::string& reason, int retry_count) {
    json payload;
    try {
        payload = json::parse(outcome.body);
    } catch (...) {
        payload = json{{"raw_body", outcome.body}};
    }

    payload["dead_letter_reason"] = reason;
    payload["retry_count"] = retry_count;
    if (!outcome.task.submission_id.empty()) {
        payload["submission_id"] = outcome.task.submission_id;
    }
    return publish_to_queue(dead_letter_exchange_name_, dead_letter_routing_key_, payload.dump());
}

int RabbitmqConsumer::extract_retry_count(const std::string& body) const {
    try {
        const auto payload = json::parse(body);
        return payload.value("retry_count", 0);
    } catch (...) {
        return 0;
    }
}

bool RabbitmqConsumer::should_requeue(const JudgeReport& report) const {
    return retryable_statuses_.count(static_cast<int>(report.overall_status)) > 0;
}

bool RabbitmqConsumer::has_pending_outcomes() {
    std::lock_guard<std::mutex> lock(outcomes_mutex_);
    return !pending_outcomes_.empty();
}

int RabbitmqConsumer::compute_retry_delay_ms(int retry_count) const {
    if (retry_count <= 0) {
        return retry_base_delay_ms_;
    }

    const auto capped_shift = std::min(retry_count - 1, 20);
    const long long factor = 1LL << capped_shift;
    const long long delay = static_cast<long long>(retry_base_delay_ms_) * factor;
    return static_cast<int>(std::min<long long>(retry_max_delay_ms_, delay));
}

int RabbitmqConsumer::compute_reconnect_delay_ms(int attempt) const {
    if (attempt <= 0) {
        return reconnect_initial_delay_ms_;
    }
    const auto capped_shift = std::min(attempt, 20);
    const long long factor = 1LL << capped_shift;
    const long long delay = static_cast<long long>(reconnect_initial_delay_ms_) * factor;
    return static_cast<int>(std::min<long long>(reconnect_max_delay_ms_, delay));
}

} // namespace oj
