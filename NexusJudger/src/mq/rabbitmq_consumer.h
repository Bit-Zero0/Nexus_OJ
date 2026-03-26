#pragma once

#include <string>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_set>
#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/tcp_socket.h>
#include <atomic>
#include "../core/execution_manager.h"

namespace oj {

class RabbitmqConsumer {
public:
    RabbitmqConsumer(ExecutionManager& exec_manager);
    ~RabbitmqConsumer();

    /**
     * @brief 连接到 RabbitMQ 服务器并开始监听队列
     * @return 是否成功启动监听循环
     */
    bool start();

    /**
     * @brief 停止监听
     */
    void stop();

    /**
     * @brief 等待消费者线程退出
     */
    void join();

    bool has_fatal_error() const;

private:
    struct PendingOutcome {
        uint64_t delivery_tag = 0;
        uint64_t connection_generation = 0;
        std::string body;
        JudgeTask task;
        JudgeReport report;
    };

    /**
     * @brief 核心监听循环，运行在独立线程中
     */
    void run();

    /**
     * @brief 处理收到的原始消息
     */
    void handle_message(amqp_envelope_t& envelope);

    void drain_pending_outcomes();
    void queue_outcome(uint64_t delivery_tag,
                       uint64_t connection_generation,
                       std::string body,
                       const JudgeTask& task,
                       const JudgeReport& report);
    bool connect_and_start_consumer();
    void cleanup_connection();
    bool declare_topology();
    bool publish_to_queue(const std::string& exchange,
                          const std::string& routing_key,
                          const std::string& body,
                          int delay_ms = 0);
    bool requeue_with_retry(const PendingOutcome& outcome, int next_retry_count);
    bool dead_letter(const PendingOutcome& outcome, const std::string& reason, int retry_count);
    int extract_retry_count(const std::string& body) const;
    bool should_requeue(const JudgeReport& report) const;
    bool has_pending_outcomes();
    int compute_retry_delay_ms(int retry_count) const;
    int compute_reconnect_delay_ms(int attempt) const;

    ExecutionManager& exec_manager_;
    std::string host_;
    int port_;
    std::string user_;
    std::string password_;
    std::string queue_name_;
    std::string exchange_name_;
    std::string dead_letter_exchange_name_;
    std::string dead_letter_queue_name_;
    std::string dead_letter_routing_key_;
    std::string routing_key_;
    std::string retry_exchange_name_;
    std::string retry_queue_name_;
    std::string retry_routing_key_;
    int retry_base_delay_ms_ = 1000;
    int retry_max_delay_ms_ = 30000;
    int reconnect_initial_delay_ms_ = 1000;
    int reconnect_max_delay_ms_ = 30000;
    int max_retries_ = 3;
    std::unordered_set<int> retryable_statuses_;
    
    amqp_connection_state_t conn_ = nullptr;
    std::atomic<bool> running_;
    std::atomic<bool> fatal_error_{false};
    std::atomic<int> in_flight_tasks_{0};
    std::atomic<bool> connected_{false};
    std::atomic<uint64_t> connection_generation_{0};
    std::mutex outcomes_mutex_;
    std::queue<PendingOutcome> pending_outcomes_;
    std::thread worker_thread_;
};

} // namespace oj
