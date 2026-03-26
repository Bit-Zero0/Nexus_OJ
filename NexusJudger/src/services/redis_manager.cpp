#include "redis_manager.h"
#include <iostream>

namespace oj {

bool RedisManager::init() {
    const auto& conf = ConfigManager::getInstance().redis();
    host_ = conf.host;
    port_ = conf.port;
    password_ = conf.password;

    std::lock_guard<std::mutex> lock(mutex_);
    for (int i = 0; i < pool_size_; ++i) {
        redisContext* ctx = redisConnect(host_.c_str(), port_);
        if (ctx == nullptr || ctx->err) {
            if (ctx) {
                std::cerr << "[Redis] Connection error: " << ctx->errstr << std::endl;
                redisFree(ctx);
            }
            continue;
        }

        if (!password_.empty()) {
            redisReply* reply = (redisReply*)redisCommand(ctx, "AUTH %s", password_.c_str());
            if (reply) freeReplyObject(reply);
        }
        pool_.push(ctx);
    }

    return !pool_.empty();
}

redisContext* RedisManager::getConnection() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pool_.empty()) {
        // 池空了，可以考虑动态扩容，这里先尝试新建一个
        redisContext* ctx = redisConnect(host_.c_str(), port_);
        if (ctx && !password_.empty()) {
            redisReply* reply = (redisReply*)redisCommand(ctx, "AUTH %s", password_.c_str());
            if (reply) freeReplyObject(reply);
        }
        return ctx;
    }
    redisContext* ctx = pool_.front();
    pool_.pop();
    return ctx;
}

void RedisManager::releaseConnection(redisContext* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lock(mutex_);
    // 如果连接出错，直接释放不放回池子
    if (ctx->err) {
        redisFree(ctx);
    } else {
        pool_.push(ctx);
    }
}

bool RedisManager::publish(const std::string& channel, const std::string& message) {
    redisContext* ctx = getConnection();
    if (!ctx || ctx->err) {
        if (ctx) releaseConnection(ctx);
        return false;
    }

    redisReply* reply = (redisReply*)redisCommand(ctx, "PUBLISH %s %s", channel.c_str(), message.c_str());
    bool success = false;
    if (reply) {
        if (reply->type != REDIS_REPLY_ERROR) {
            success = true;
        }
        freeReplyObject(reply);
    }

    releaseConnection(ctx);
    return success;
}

bool RedisManager::setWithTTL(const std::string& key, const std::string& value, int ttl_sec) {
    redisContext* ctx = getConnection();
    if (!ctx || ctx->err) {
        if (ctx) releaseConnection(ctx);
        return false;
    }

    redisReply* reply =
        static_cast<redisReply*>(redisCommand(ctx, "SETEX %s %d %s", key.c_str(), ttl_sec, value.c_str()));
    const bool success = reply != nullptr && reply->type != REDIS_REPLY_ERROR;
    if (reply) {
        freeReplyObject(reply);
    }

    releaseConnection(ctx);
    return success;
}

bool RedisManager::del(const std::string& key) {
    redisContext* ctx = getConnection();
    if (!ctx || ctx->err) {
        if (ctx) releaseConnection(ctx);
        return false;
    }

    redisReply* reply = static_cast<redisReply*>(redisCommand(ctx, "DEL %s", key.c_str()));
    const bool success = reply != nullptr && reply->type != REDIS_REPLY_ERROR;
    if (reply) {
        freeReplyObject(reply);
    }

    releaseConnection(ctx);
    return success;
}

void RedisManager::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!pool_.empty()) {
        redisFree(pool_.front());
        pool_.pop();
    }
}

} // namespace oj
