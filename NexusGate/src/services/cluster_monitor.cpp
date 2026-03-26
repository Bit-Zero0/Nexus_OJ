#include "services/cluster_monitor.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sys/time.h>

#include <hiredis/hiredis.h>

namespace nexus_gate {

using json = nlohmann::json;

ClusterMonitor::ClusterMonitor(const RedisConfig& config) : config_(config) {}

namespace {

long long current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

double clamp_utilization(double value) {
    if (value < 0.0) {
        return 0.0;
    }
    if (value > 1.0) {
        return 1.0;
    }
    return value;
}

}  // namespace

redisContext* ClusterMonitor::connect() const {
    auto* context = redisConnect(config_.host.c_str(), config_.port);
    if (context == nullptr || context->err) {
        if (context != nullptr) {
            redisFree(context);
        }
        return nullptr;
    }

    timeval timeout{};
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    redisSetTimeout(context, timeout);

    if (!config_.password.empty()) {
        auto* reply = static_cast<redisReply*>(redisCommand(context, "AUTH %s", config_.password.c_str()));
        if (reply == nullptr || reply->type == REDIS_REPLY_ERROR) {
            if (reply != nullptr) {
                freeReplyObject(reply);
            }
            redisFree(context);
            return nullptr;
        }
        freeReplyObject(reply);
    }

    return context;
}

std::vector<std::string> ClusterMonitor::scan_keys(redisContext* context) const {
    std::vector<std::string> keys;
    std::string cursor = "0";

    do {
        auto* reply = static_cast<redisReply*>(redisCommand(
            context,
            "SCAN %s MATCH %s* COUNT %d",
            cursor.c_str(),
            config_.stats_prefix.c_str(),
            config_.stats_scan_count));
        if (reply == nullptr || reply->type != REDIS_REPLY_ARRAY || reply->elements != 2) {
            if (reply != nullptr) {
                freeReplyObject(reply);
            }
            break;
        }

        cursor = reply->element[0]->str;
        auto* key_array = reply->element[1];
        if (key_array != nullptr && key_array->type == REDIS_REPLY_ARRAY) {
            for (size_t i = 0; i < key_array->elements; ++i) {
                if (key_array->element[i] != nullptr && key_array->element[i]->str != nullptr) {
                    keys.emplace_back(key_array->element[i]->str);
                }
            }
        }

        freeReplyObject(reply);
    } while (cursor != "0");

    std::sort(keys.begin(), keys.end());
    return keys;
}

std::string ClusterMonitor::node_id_from_key(const std::string& key) const {
    if (key.rfind(config_.stats_prefix, 0) == 0) {
        return key.substr(config_.stats_prefix.size());
    }
    return key;
}

json ClusterMonitor::build_node_snapshot(const std::string& key,
                                         const json& raw_node,
                                         long long ttl_sec,
                                         long long now_ms) const {
    json node = raw_node.is_object() ? raw_node : json::object();
    node["key"] = key;
    node["node_id"] = raw_node.value("node_id", node_id_from_key(key));
    node["ttl_sec"] = ttl_sec;

    const auto active_tasks = raw_node.value("active_tasks", 0);
    const auto capacity = raw_node.value("capacity", raw_node.value("max_concurrency", 0));
    const auto queue_depth = raw_node.value("queue_depth", 0);
    const auto cpu_usage = raw_node.value("cpu_usage", 0.0);
    const auto memory_usage = raw_node.value("memory_usage", 0.0);
    const auto busy_flag = raw_node.value("busy", false);
    const auto last_heartbeat_ms = raw_node.value("last_heartbeat_ms", raw_node.value("timestamp_ms", 0LL));

    node["active_tasks"] = active_tasks;
    node["capacity"] = capacity;
    node["queue_depth"] = queue_depth;
    node["cpu_usage"] = cpu_usage;
    node["memory_usage"] = memory_usage;
    node["last_heartbeat_ms"] = last_heartbeat_ms;

    const bool ttl_expired = ttl_sec <= 0;
    const bool heartbeat_stale =
        last_heartbeat_ms > 0 &&
        (now_ms - last_heartbeat_ms > static_cast<long long>(config_.stats_stale_after_sec) * 1000LL);
    const bool unhealthy = ttl_expired || heartbeat_stale;

    double utilization = 0.0;
    if (capacity > 0) {
        utilization = static_cast<double>(active_tasks) / static_cast<double>(capacity);
    }
    utilization = std::max(utilization, cpu_usage);
    utilization = std::max(utilization, memory_usage);
    utilization = clamp_utilization(utilization);

    const bool busy = !unhealthy &&
                      (busy_flag || queue_depth > 0 || (capacity > 0 && active_tasks >= capacity) ||
                       utilization >= 0.8);

    node["utilization"] = utilization;
    node["status"] = unhealthy ? "unhealthy" : (busy ? "busy" : "online");
    return node;
}

json ClusterMonitor::snapshot() const {
    json result{
        {"online_nodes", 0},
        {"busy_nodes", 0},
        {"unhealthy_nodes", 0},
        {"total_nodes", 0},
        {"avg_utilization", 0.0},
        {"nodes", json::array()}};

    auto* context = connect();
    if (context == nullptr) {
        result["error"] = "redis_unavailable";
        return result;
    }

    const auto keys = scan_keys(context);
    if (keys.empty()) {
        redisFree(context);
        return result;
    }

    const auto now_ms = current_time_ms();
    double utilization_sum = 0.0;
    int healthy_nodes = 0;

    for (const auto& key : keys) {
        auto* value_reply = static_cast<redisReply*>(redisCommand(context, "GET %s", key.c_str()));
        if (value_reply == nullptr || value_reply->type != REDIS_REPLY_STRING) {
            if (value_reply != nullptr) {
                freeReplyObject(value_reply);
            }
            continue;
        }

        json raw_node;
        try {
            raw_node = json::parse(value_reply->str);
        } catch (...) {
            raw_node = json{{"raw", value_reply->str}};
        }

        auto* ttl_reply = static_cast<redisReply*>(redisCommand(context, "TTL %s", key.c_str()));
        long long ttl_sec = -2;
        if (ttl_reply != nullptr && ttl_reply->type == REDIS_REPLY_INTEGER) {
            ttl_sec = ttl_reply->integer;
        }
        if (ttl_reply != nullptr) {
            freeReplyObject(ttl_reply);
        }

        auto node = build_node_snapshot(key, raw_node, ttl_sec, now_ms);
        result["nodes"].push_back(node);

        result["total_nodes"] = result["total_nodes"].get<int>() + 1;
        const auto status = node.value("status", "unknown");
        if (status == "online") {
            result["online_nodes"] = result["online_nodes"].get<int>() + 1;
            utilization_sum += node.value("utilization", 0.0);
            ++healthy_nodes;
        } else if (status == "busy") {
            result["busy_nodes"] = result["busy_nodes"].get<int>() + 1;
            result["online_nodes"] = result["online_nodes"].get<int>() + 1;
            utilization_sum += node.value("utilization", 0.0);
            ++healthy_nodes;
        } else if (status == "unhealthy") {
            result["unhealthy_nodes"] = result["unhealthy_nodes"].get<int>() + 1;
        }

        freeReplyObject(value_reply);
    }

    if (healthy_nodes > 0) {
        result["avg_utilization"] = utilization_sum / static_cast<double>(healthy_nodes);
    }

    redisFree(context);
    return result;
}

}  // namespace nexus_gate
