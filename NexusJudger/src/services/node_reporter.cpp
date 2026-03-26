#include "node_reporter.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <thread>

#include "../common/config.h"
#include "../common/json_serializer.h"
#include "redis_manager.h"

namespace oj {

namespace {

long long current_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

double clamp01(double value) {
    return std::max(0.0, std::min(1.0, value));
}

}  // namespace

NodeReporter::NodeReporter(const ExecutionManager& exec_manager) : exec_manager_(exec_manager) {}

bool NodeReporter::report_once() const {
    const auto& redis_conf = ConfigManager::getInstance().redis();
    const auto& judger_conf = ConfigManager::getInstance().judger();

    const int active_tasks = exec_manager_.activeTaskCount();
    const int capacity = std::max(1, exec_manager_.computeCapacity());
    const double cpu_usage = current_cpu_usage();
    const double memory_usage = current_memory_usage();
    const double utilization = std::max(
        clamp01(static_cast<double>(active_tasks) / static_cast<double>(capacity)),
        std::max(cpu_usage, memory_usage));

    json payload = {
        {"node_id", judger_conf.node_id},
        {"active_tasks", active_tasks},
        {"capacity", capacity},
        {"busy", active_tasks >= capacity || utilization >= 0.8},
        {"queue_depth", 0},
        {"cpu_usage", cpu_usage},
        {"memory_usage", memory_usage},
        {"utilization", utilization},
        {"last_heartbeat_ms", current_time_ms()},
        {"supported_lanes", json::array({detect_lane()})},
        {"supported_modes", json::array({"acm", "functional"})}};

    return RedisManager::getInstance().setWithTTL(stats_key(), payload.dump(), redis_conf.stats_ttl_sec);
}

void NodeReporter::clear() const {
    RedisManager::getInstance().del(stats_key());
}

std::string NodeReporter::stats_key() const {
    const auto& redis_conf = ConfigManager::getInstance().redis();
    const auto& judger_conf = ConfigManager::getInstance().judger();
    return redis_conf.stats_prefix + judger_conf.node_id;
}

std::string NodeReporter::detect_lane() const {
    const auto& queue_name = ConfigManager::getInstance().mq().queue_name;
    if (queue_name.find("fast") != std::string::npos) {
        return "fast";
    }
    if (queue_name.find("heavy") != std::string::npos) {
        return "heavy";
    }
    return "normal";
}

double NodeReporter::current_cpu_usage() const {
    const auto capacity = std::max(1u, std::thread::hardware_concurrency());
    double loadavg = 0.0;
    if (getloadavg(&loadavg, 1) != 1) {
        return 0.0;
    }
    return clamp01(loadavg / static_cast<double>(capacity));
}

double NodeReporter::current_memory_usage() const {
    std::ifstream statm("/proc/self/statm");
    long total_pages = 0;
    long resident_pages = 0;
    if (!(statm >> total_pages >> resident_pages) || total_pages <= 0) {
        return 0.0;
    }

    const long page_size = sysconf(_SC_PAGESIZE);
    const auto resident_bytes = static_cast<double>(resident_pages) * static_cast<double>(page_size);
    const auto configured_capacity_bytes =
        static_cast<double>(std::max(1, exec_manager_.computeCapacity())) * 512.0 * 1024.0 * 1024.0;
    return clamp01(resident_bytes / configured_capacity_bytes);
}

}  // namespace oj
