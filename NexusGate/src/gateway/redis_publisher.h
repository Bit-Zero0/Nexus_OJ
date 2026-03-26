#pragma once

#include <string>

#include "common/config.h"

namespace nexus_gate {

class RedisPublisher {
public:
    explicit RedisPublisher(const RedisConfig& config);

    bool publish_submission_update(const std::string& submission_id, const std::string& payload) const;

private:
    RedisConfig config_;
};

}  // namespace nexus_gate
