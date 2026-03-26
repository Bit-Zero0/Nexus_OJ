#pragma once

#include <mutex>
#include <string>
#include "common/config.h"

namespace nexus_gate {

class RabbitMqPublisher {
public:
    explicit RabbitMqPublisher(const RabbitMqConfig& config);
    ~RabbitMqPublisher();
    bool publish(const std::string& message);
    bool publish(const std::string& message, const std::string& queue_name, const std::string& routing_key);

private:
    bool ensure_connected();
    void reset_connection();
    bool publish_impl(const std::string& message, const std::string& queue_name, const std::string& routing_key);

    RabbitMqConfig config_;
    std::mutex mutex_;
    void* connection_ = nullptr;
    bool channel_open_ = false;
};

}  // namespace nexus_gate
