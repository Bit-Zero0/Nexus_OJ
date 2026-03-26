#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <drogon/WebSocketConnection.h>

namespace nexus_gate {

struct SubscriptionChange {
    bool ok = false;
    bool changed = false;
    size_t total_subscriptions = 0;
    std::string code;
};

class SubmissionHub {
public:
    std::string register_connection(const drogon::WebSocketConnectionPtr& connection,
                                    const std::string& connection_id);
    SubscriptionChange subscribe(const std::string& submission_id,
                                 const drogon::WebSocketConnectionPtr& connection,
                                 size_t max_subscriptions);
    SubscriptionChange unsubscribe(const std::string& submission_id,
                                   const drogon::WebSocketConnectionPtr& connection);
    void unsubscribe(const drogon::WebSocketConnectionPtr& connection);
    void broadcast(const std::string& submission_id, const std::string& payload);
    std::vector<std::string> list_subscriptions(const drogon::WebSocketConnectionPtr& connection);
    std::string connection_id(const drogon::WebSocketConnectionPtr& connection);
    void touch(const drogon::WebSocketConnectionPtr& connection, long long last_seen_ms);

private:
    struct ConnectionState {
        std::string connection_id;
        drogon::WebSocketConnectionPtr connection;
        std::unordered_set<std::string> subscriptions;
        long long last_seen_ms = 0;
    };

    std::mutex mutex_;
    std::unordered_map<std::string, std::unordered_set<void*>> subscriptions_;
    std::unordered_map<void*, ConnectionState> connections_;
};

}  // namespace nexus_gate
