#include "security/rate_limiter.h"

namespace nexus_gate {

RateLimiter::RateLimiter(size_t requests_per_minute)
    : limit_(requests_per_minute == 0 ? 1 : requests_per_minute),
      window_(std::chrono::seconds(60)) {}

bool RateLimiter::allow(const std::string& key) {
    const auto now = Clock::now();
    const auto boundary = now - window_;

    std::lock_guard<std::mutex> lock(mutex_);
    auto& bucket = buckets_[key];
    while (!bucket.empty() && bucket.front() < boundary) {
        bucket.pop_front();
    }

    if (bucket.size() >= limit_) {
        return false;
    }

    bucket.push_back(now);
    return true;
}

}  // namespace nexus_gate
