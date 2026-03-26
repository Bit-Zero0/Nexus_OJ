#include "services/task_router.h"

#include <algorithm>

namespace nexus_gate {

TaskRouter::TaskRouter(const RabbitMqConfig& rabbitmq_config, const RoutingConfig& routing_config)
    : rabbitmq_config_(rabbitmq_config), routing_config_(routing_config) {}

std::string TaskRouter::classify_lane(const oj::JudgeTask& task) const {
    if (task.judge_method == oj::JudgeMethod::SPJ || task.judge_mode == oj::JudgeMode::Functional ||
        task.rlimit.max_mem_limit_mb >= routing_config_.heavy_min_mem_limit_mb ||
        task.rlimit.max_time_limit_sec >= routing_config_.heavy_min_time_limit_sec) {
        return "heavy";
    }

    if (task.judge_mode == oj::JudgeMode::ACM && task.judge_method == oj::JudgeMethod::Normal &&
        task.rlimit.max_mem_limit_mb <= routing_config_.fast_max_mem_limit_mb &&
        task.rlimit.max_time_limit_sec <= routing_config_.fast_max_time_limit_sec) {
        return "fast";
    }

    return "normal";
}

bool TaskRouter::lane_available(const nlohmann::json& cluster_snapshot, const std::string& lane) const {
    if (!cluster_snapshot.contains("nodes") || !cluster_snapshot.at("nodes").is_array()) {
        return false;
    }

    for (const auto& node : cluster_snapshot.at("nodes")) {
        const auto status = node.value("status", "unknown");
        if (status == "unhealthy") {
            continue;
        }

        if (!node.contains("supported_lanes") || !node.at("supported_lanes").is_array()) {
            return true;
        }

        for (const auto& supported_lane : node.at("supported_lanes")) {
            if (supported_lane.is_string() && supported_lane.get<std::string>() == lane) {
                return true;
            }
        }
    }

    return false;
}

bool TaskRouter::lane_has_online_capacity(const nlohmann::json& cluster_snapshot, const std::string& lane) const {
    if (!cluster_snapshot.contains("nodes") || !cluster_snapshot.at("nodes").is_array()) {
        return false;
    }

    for (const auto& node : cluster_snapshot.at("nodes")) {
        const auto status = node.value("status", "unknown");
        if (status != "online") {
            continue;
        }

        if (!node.contains("supported_lanes") || !node.at("supported_lanes").is_array()) {
            return true;
        }

        for (const auto& supported_lane : node.at("supported_lanes")) {
            if (supported_lane.is_string() && supported_lane.get<std::string>() == lane) {
                return true;
            }
        }
    }

    return false;
}

RouteDecision TaskRouter::route_for_lane(const std::string& lane, std::string reason, bool degraded) const {
    if (lane == "fast") {
        return RouteDecision{lane, rabbitmq_config_.fast_queue_name, rabbitmq_config_.fast_routing_key, std::move(reason), degraded};
    }
    if (lane == "heavy") {
        return RouteDecision{lane, rabbitmq_config_.heavy_queue_name, rabbitmq_config_.heavy_routing_key, std::move(reason), degraded};
    }
    return RouteDecision{"normal",
                         rabbitmq_config_.normal_queue_name,
                         rabbitmq_config_.normal_routing_key,
                         std::move(reason),
                         degraded};
}

RouteDecision TaskRouter::route(const oj::JudgeTask& task, const nlohmann::json& cluster_snapshot) const {
    const auto classified_lane = classify_lane(task);
    if (!cluster_snapshot.contains("nodes") || !cluster_snapshot.at("nodes").is_array() ||
        cluster_snapshot.at("nodes").empty()) {
        return route_for_lane(classified_lane, "classified_without_cluster_snapshot", false);
    }

    if (lane_available(cluster_snapshot, classified_lane)) {
        const auto reason = lane_has_online_capacity(cluster_snapshot, classified_lane)
                                ? "classified_with_available_capacity"
                                : "classified_with_busy_cluster";
        return route_for_lane(classified_lane, reason, false);
    }

    if (routing_config_.fallback_to_normal_when_unavailable && classified_lane != "normal" &&
        lane_available(cluster_snapshot, "normal")) {
        return route_for_lane(
            "normal", "fallback_from_" + classified_lane + "_to_normal_due_to_lane_unavailability", true);
    }

    return route_for_lane(classified_lane, "classified_but_lane_unavailable", true);
}

}  // namespace nexus_gate
