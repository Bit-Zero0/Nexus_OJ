#pragma once

#include <memory>

#include "gateway/redis_bridge.h"
#include "gateway/redis_publisher.h"
#include "gateway/submission_hub.h"
#include "security/auth.h"
#include "security/rate_limiter.h"
#include "services/cluster_monitor.h"
#include "services/easy_judger.h"
#include "services/problem_service.h"
#include "services/postgres_client.h"
#include "services/rabbitmq_publisher.h"
#include "services/submission_service.h"
#include "services/task_router.h"

namespace nexus_gate {

class AppContext {
public:
    static void init();
    static AppContext& instance();

    AuthService& auth() { return *auth_; }
    RateLimiter& rate_limiter() { return *rate_limiter_; }
    SubmissionHub& submission_hub() { return *submission_hub_; }
    RedisBridge& redis_bridge() { return *redis_bridge_; }
    RedisPublisher& redis_publisher() { return *redis_publisher_; }
    RabbitMqPublisher& publisher() { return *publisher_; }
    ClusterMonitor& cluster_monitor() { return *cluster_monitor_; }
    EasyJudger& easy_judger() { return *easy_judger_; }
    TaskRouter& task_router() { return *task_router_; }
    ProblemService& problem_service() { return *problem_service_; }
    PostgresClient& postgres() { return *postgres_; }
    SubmissionService& submission_service() { return *submission_service_; }

private:
    AppContext();

    static std::unique_ptr<AppContext> instance_;

    std::unique_ptr<AuthService> auth_;
    std::unique_ptr<RateLimiter> rate_limiter_;
    std::unique_ptr<SubmissionHub> submission_hub_;
    std::unique_ptr<RedisBridge> redis_bridge_;
    std::unique_ptr<RedisPublisher> redis_publisher_;
    std::unique_ptr<PostgresClient> postgres_;
    std::unique_ptr<RabbitMqPublisher> publisher_;
    std::unique_ptr<ClusterMonitor> cluster_monitor_;
    std::unique_ptr<EasyJudger> easy_judger_;
    std::unique_ptr<TaskRouter> task_router_;
    std::unique_ptr<ProblemService> problem_service_;
    std::unique_ptr<SubmissionService> submission_service_;
};

}  // namespace nexus_gate
