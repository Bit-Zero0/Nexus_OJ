#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace nexus_gate {

class RateLimiter {
public:
    explicit RateLimiter(size_t requests_per_minute);

    bool allow(const std::string& key);

private:
    using Clock = std::chrono::steady_clock;

    size_t limit_;
    std::chrono::seconds window_;
    std::mutex mutex_;
    std::unordered_map<std::string, std::deque<Clock::time_point>> buckets_;
};

}  // namespace nexus_gate
