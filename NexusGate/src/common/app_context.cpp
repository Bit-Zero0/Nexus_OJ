#include "common/app_context.h"

#include <stdexcept>

#include "common/config.h"

namespace nexus_gate {

std::unique_ptr<AppContext> AppContext::instance_;

AppContext::AppContext() {
    const auto& config = ConfigManager::instance();
    auth_ = std::make_unique<AuthService>(config.gate());
    rate_limiter_ = std::make_unique<RateLimiter>(config.gate().requests_per_minute);
    submission_hub_ = std::make_unique<SubmissionHub>();
    postgres_ = std::make_unique<PostgresClient>(config.postgres());
    publisher_ = std::make_unique<RabbitMqPublisher>(config.rabbitmq());
    cluster_monitor_ = std::make_unique<ClusterMonitor>(config.redis());
    redis_bridge_ = std::make_unique<RedisBridge>(config.redis(), *submission_hub_);
    redis_publisher_ = std::make_unique<RedisPublisher>(config.redis());
    easy_judger_ = std::make_unique<EasyJudger>();
    task_router_ = std::make_unique<TaskRouter>(config.rabbitmq(), config.routing());
    problem_service_ = std::make_unique<ProblemService>(config.problem(), *easy_judger_, postgres_.get());
    submission_service_ = std::make_unique<SubmissionService>(postgres_.get());
    submission_service_->ensure_schema();
}

void AppContext::init() {
    if (!instance_) {
        instance_ = std::unique_ptr<AppContext>(new AppContext());
    }
}

AppContext& AppContext::instance() {
    if (!instance_) {
        throw std::runtime_error("AppContext not initialized");
    }
    return *instance_;
}

}  // namespace nexus_gate
