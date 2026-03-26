#include "gateway/redis_bridge.h"

#include <chrono>
#include <iostream>
#include <poll.h>
#include <sys/time.h>
#include <sys/socket.h>

#include <hiredis/hiredis.h>

#include "common/app_context.h"
#include "gateway/submission_hub.h"
#include "utils/json.hpp"

namespace nexus_gate {

using json = nlohmann::json;

RedisBridge::RedisBridge(const RedisConfig& config, SubmissionHub& hub)
    : config_(config), hub_(hub) {}

RedisBridge::~RedisBridge() {
    stop();
}

void RedisBridge::start() {
    if (running_.exchange(true)) {
        return;
    }
    worker_ = std::thread(&RedisBridge::run, this);
}

void RedisBridge::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    close_active_context();
    if (worker_.joinable()) {
        worker_.join();
    }
}

redisContext* RedisBridge::connect() const {
    auto* context = redisConnect(config_.host.c_str(), config_.port);
    if (context == nullptr || context->err) {
        if (context != nullptr) {
            std::cerr << "[NexusGate] Redis connect failed: " << context->errstr << std::endl;
            redisFree(context);
        }
        return nullptr;
    }

    if (!config_.password.empty()) {
        auto* reply = static_cast<redisReply*>(redisCommand(context, "AUTH %s", config_.password.c_str()));
        if (reply == nullptr || reply->type == REDIS_REPLY_ERROR) {
            std::cerr << "[NexusGate] Redis auth failed" << std::endl;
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

std::string RedisBridge::wrap_message(const std::string& raw_message) const {
    json payload;
    try {
        payload = json::parse(raw_message);
    } catch (...) {
        payload = json{{"raw", raw_message}};
    }

    json envelope{
        {"event", "update"},
        {"data", payload},
        {"timestamp_ms", std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count()}};
    return envelope.dump();
}

std::string RedisBridge::extract_submission_id(const std::string& channel) const {
    constexpr char prefix[] = "submission_updates:";
    if (channel.rfind(prefix, 0) != 0) {
        return {};
    }
    return channel.substr(sizeof(prefix) - 1);
}

void RedisBridge::close_active_context() {
    std::lock_guard<std::mutex> lock(context_mutex_);
    if (active_context_ == nullptr) {
        return;
    }
    shutdown(active_context_->fd, SHUT_RDWR);
}

void RedisBridge::run() {
    while (running_) {
        auto* context = connect();
        if (context == nullptr) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(context_mutex_);
            active_context_ = context;
        }

        auto* subscribe_reply = static_cast<redisReply*>(
            redisCommand(context, "PSUBSCRIBE %s", config_.pubsub_pattern.c_str()));
        if (subscribe_reply == nullptr || subscribe_reply->type == REDIS_REPLY_ERROR) {
            if (subscribe_reply != nullptr) {
                freeReplyObject(subscribe_reply);
            }
            {
                std::lock_guard<std::mutex> lock(context_mutex_);
                if (active_context_ == context) {
                    active_context_ = nullptr;
                }
            }
            redisFree(context);
            if (running_) {
                std::cerr << "[NexusGate] Redis PSUBSCRIBE failed, retrying..." << std::endl;
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            continue;
        }
        if (subscribe_reply != nullptr) {
            freeReplyObject(subscribe_reply);
        }

        while (running_) {
            pollfd poll_fd{};
            poll_fd.fd = context->fd;
            poll_fd.events = POLLIN;

            const int poll_result = poll(&poll_fd, 1, 1000);
            if (poll_result == 0) {
                continue;
            }
            if (poll_result < 0) {
                break;
            }
            if ((poll_fd.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
                break;
            }
            if ((poll_fd.revents & POLLIN) == 0) {
                continue;
            }

            if (redisBufferRead(context) != REDIS_OK) {
                break;
            }

            while (running_) {
                void* raw_reply = nullptr;
                const int parse_result = redisGetReplyFromReader(context, &raw_reply);
                if (parse_result != REDIS_OK) {
                    raw_reply = nullptr;
                    break;
                }
                if (raw_reply == nullptr) {
                    break;
                }

                auto* reply = static_cast<redisReply*>(raw_reply);
                if (reply->type == REDIS_REPLY_ARRAY && reply->elements >= 4 &&
                    reply->element[0] != nullptr && reply->element[0]->str != nullptr &&
                    std::string(reply->element[0]->str) == "pmessage") {
                    const std::string channel = reply->element[2]->str;
                    const std::string submission_id = extract_submission_id(channel);
                    if (!submission_id.empty() && submission_id != "all") {
                        try {
                            AppContext::instance().submission_service().apply_update(
                                submission_id, json::parse(reply->element[3]->str));
                        } catch (...) {
                        }
                        hub_.broadcast(submission_id, wrap_message(reply->element[3]->str));
                    }
                }

                freeReplyObject(reply);
            }
        }

        {
            std::lock_guard<std::mutex> lock(context_mutex_);
            if (active_context_ == context) {
                active_context_ = nullptr;
            }
        }
        redisFree(context);
        if (running_) {
            std::cerr << "[NexusGate] Redis subscription disconnected, retrying..." << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
}

}  // namespace nexus_gate
