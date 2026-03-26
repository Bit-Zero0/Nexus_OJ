#include "gateway/redis_publisher.h"

#include <hiredis/hiredis.h>

namespace nexus_gate {

RedisPublisher::RedisPublisher(const RedisConfig& config) : config_(config) {}

bool RedisPublisher::publish_submission_update(const std::string& submission_id,
                                               const std::string& payload) const {
    auto* context = redisConnect(config_.host.c_str(), config_.port);
    if (context == nullptr || context->err) {
        if (context != nullptr) {
            redisFree(context);
        }
        return false;
    }

    if (!config_.password.empty()) {
        auto* auth_reply = static_cast<redisReply*>(redisCommand(context, "AUTH %s", config_.password.c_str()));
        if (auth_reply == nullptr || auth_reply->type == REDIS_REPLY_ERROR) {
            if (auth_reply != nullptr) {
                freeReplyObject(auth_reply);
            }
            redisFree(context);
            return false;
        }
        freeReplyObject(auth_reply);
    }

    const std::string channel = "submission_updates:" + submission_id;
    auto* reply = static_cast<redisReply*>(redisCommand(context, "PUBLISH %s %s", channel.c_str(), payload.c_str()));
    const bool ok = reply != nullptr && reply->type != REDIS_REPLY_ERROR;
    if (reply != nullptr) {
        freeReplyObject(reply);
    }
    redisFree(context);
    return ok;
}

}  // namespace nexus_gate
