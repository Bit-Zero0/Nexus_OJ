#pragma once

#include <string>

#include "common/config.h"
#include "common/types.h"
#include "utils/json.hpp"

namespace nexus_gate {

struct RouteDecision {
    std::string lane;
    std::string queue_name;
    std::string routing_key;
    std::string reason;
    bool degraded = false;
};

class TaskRouter {
public:
    TaskRouter(const RabbitMqConfig& rabbitmq_config, const RoutingConfig& routing_config);

    RouteDecision route(const oj::JudgeTask& task, const nlohmann::json& cluster_snapshot) const;

private:
    std::string classify_lane(const oj::JudgeTask& task) const;
    bool lane_available(const nlohmann::json& cluster_snapshot, const std::string& lane) const;
    bool lane_has_online_capacity(const nlohmann::json& cluster_snapshot, const std::string& lane) const;
    RouteDecision route_for_lane(const std::string& lane, std::string reason, bool degraded) const;

    RabbitMqConfig rabbitmq_config_;
    RoutingConfig routing_config_;
};

}  // namespace nexus_gate
