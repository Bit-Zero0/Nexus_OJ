#include <cstdlib>
#include <iostream>

#include "services/task_router.h"

using nexus_gate::RouteDecision;
using nexus_gate::RoutingConfig;
using nexus_gate::TaskRouter;
using nlohmann::json;

namespace {

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

oj::JudgeTask make_task(size_t mem_mb, size_t time_sec, oj::JudgeMode mode = oj::JudgeMode::ACM) {
    oj::JudgeTask task;
    task.judge_mode = mode;
    task.judge_method = oj::JudgeMethod::Normal;
    task.rlimit.max_mem_limit_mb = mem_mb;
    task.rlimit.max_time_limit_sec = time_sec;
    return task;
}

}  // namespace

int main() {
    nexus_gate::RabbitMqConfig mq;
    mq.fast_queue_name = "judge_tasks_fast";
    mq.normal_queue_name = "judge_tasks";
    mq.heavy_queue_name = "judge_tasks_heavy";
    mq.fast_routing_key = "judge_tasks_fast";
    mq.normal_routing_key = "judge_tasks";
    mq.heavy_routing_key = "judge_tasks_heavy";

    RoutingConfig routing;
    TaskRouter router(mq, routing);

    const json healthy_cluster = {
        {"nodes",
         json::array(
             {{{"node_id", "n1"}, {"status", "online"}, {"supported_lanes", json::array({"fast", "normal", "heavy"})}}})}};

    auto fast = router.route(make_task(128, 1), healthy_cluster);
    expect(fast.lane == "fast", "light ACM task should route to fast");

    auto heavy = router.route(make_task(1024, 10), healthy_cluster);
    expect(heavy.lane == "heavy", "heavy task should route to heavy");

    const json no_heavy_cluster = {
        {"nodes",
         json::array(
             {{{"node_id", "n2"}, {"status", "online"}, {"supported_lanes", json::array({"normal"})}}})}};

    auto degraded = router.route(make_task(1024, 10), no_heavy_cluster);
    expect(degraded.lane == "normal", "heavy task should fall back to normal when heavy lane unavailable");
    expect(degraded.degraded, "fallback route should be marked degraded");

    auto functional = make_task(128, 1, oj::JudgeMode::Functional);
    auto functional_route = router.route(functional, healthy_cluster);
    expect(functional_route.lane == "heavy", "functional mode should route to heavy");

    std::cout << "task_router tests passed" << std::endl;
    return 0;
}
