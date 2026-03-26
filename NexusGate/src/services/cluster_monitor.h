#pragma once

#include <string>
#include <vector>

#include "common/config.h"
#include "utils/json.hpp"

struct redisContext;

namespace nexus_gate {

class ClusterMonitor {
public:
    explicit ClusterMonitor(const RedisConfig& config);

    nlohmann::json snapshot() const;

private:
    std::vector<std::string> scan_keys(redisContext* context) const;
    nlohmann::json build_node_snapshot(const std::string& key,
                                       const nlohmann::json& raw_node,
                                       long long ttl_sec,
                                       long long now_ms) const;
    std::string node_id_from_key(const std::string& key) const;

    redisContext* connect() const;

    RedisConfig config_;
};

}  // namespace nexus_gate
