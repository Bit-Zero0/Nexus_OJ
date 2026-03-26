#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "common/config.h"

struct redisContext;

namespace nexus_gate {

class SubmissionHub;

class RedisBridge {
public:
    RedisBridge(const RedisConfig& config, SubmissionHub& hub);
    ~RedisBridge();

    void start();
    void stop();

private:
    void run();
    redisContext* connect() const;
    std::string wrap_message(const std::string& raw_message) const;
    std::string extract_submission_id(const std::string& channel) const;
    void close_active_context();

    RedisConfig config_;
    SubmissionHub& hub_;
    std::atomic<bool> running_{false};
    std::thread worker_;
    mutable std::mutex context_mutex_;
    redisContext* active_context_ = nullptr;
};

}  // namespace nexus_gate
