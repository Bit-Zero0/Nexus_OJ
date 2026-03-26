#include "gateway/submission_hub.h"

#include <algorithm>
#include <vector>

namespace nexus_gate {

std::string SubmissionHub::register_connection(const drogon::WebSocketConnectionPtr& connection,
                                               const std::string& connection_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    auto& state = connections_[key];
    state.connection = connection;
    state.connection_id = connection_id;
    return state.connection_id;
}

SubscriptionChange SubmissionHub::subscribe(const std::string& submission_id,
                                            const drogon::WebSocketConnectionPtr& connection,
                                            size_t max_subscriptions) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    auto& state = connections_[key];
    state.connection = connection;

    if (state.subscriptions.count(submission_id) != 0) {
        return SubscriptionChange{false, false, state.subscriptions.size(), "DUPLICATE_SUBSCRIPTION"};
    }
    if (state.subscriptions.size() >= max_subscriptions) {
        return SubscriptionChange{false, false, state.subscriptions.size(), "TOO_MANY_SUBSCRIPTIONS"};
    }

    subscriptions_[submission_id].insert(key);
    state.subscriptions.insert(submission_id);
    return SubscriptionChange{true, true, state.subscriptions.size(), {}};
}

SubscriptionChange SubmissionHub::unsubscribe(const std::string& submission_id,
                                              const drogon::WebSocketConnectionPtr& connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    const auto conn_it = connections_.find(key);
    if (conn_it == connections_.end() || conn_it->second.subscriptions.count(submission_id) == 0) {
        return SubscriptionChange{false, false, 0, "NOT_SUBSCRIBED"};
    }

    auto subs_it = subscriptions_.find(submission_id);
    if (subs_it != subscriptions_.end()) {
        subs_it->second.erase(key);
        if (subs_it->second.empty()) {
            subscriptions_.erase(subs_it);
        }
    }

    conn_it->second.subscriptions.erase(submission_id);
    return SubscriptionChange{true, true, conn_it->second.subscriptions.size(), {}};
}

void SubmissionHub::unsubscribe(const drogon::WebSocketConnectionPtr& connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    const auto conn_it = connections_.find(key);
    if (conn_it == connections_.end()) {
        return;
    }

    for (const auto& submission_id : conn_it->second.subscriptions) {
        auto subs_it = subscriptions_.find(submission_id);
        if (subs_it != subscriptions_.end()) {
            subs_it->second.erase(key);
            if (subs_it->second.empty()) {
                subscriptions_.erase(subs_it);
            }
        }
    }

    connections_.erase(conn_it);
}

void SubmissionHub::broadcast(const std::string& submission_id, const std::string& payload) {
    std::vector<drogon::WebSocketConnectionPtr> targets;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = subscriptions_.find(submission_id);
        if (it == subscriptions_.end()) {
            return;
        }

        for (const auto connection_key : it->second) {
            const auto conn_it = connections_.find(connection_key);
            if (conn_it != connections_.end()) {
                targets.push_back(conn_it->second.connection);
            }
        }
    }

    for (const auto& connection : targets) {
        connection->send(payload);
    }
}

std::vector<std::string> SubmissionHub::list_subscriptions(const drogon::WebSocketConnectionPtr& connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    const auto conn_it = connections_.find(key);
    if (conn_it == connections_.end()) {
        return {};
    }

    std::vector<std::string> result(conn_it->second.subscriptions.begin(), conn_it->second.subscriptions.end());
    std::sort(result.begin(), result.end());
    return result;
}

std::string SubmissionHub::connection_id(const drogon::WebSocketConnectionPtr& connection) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    const auto conn_it = connections_.find(key);
    if (conn_it == connections_.end()) {
        return {};
    }
    return conn_it->second.connection_id;
}

void SubmissionHub::touch(const drogon::WebSocketConnectionPtr& connection, long long last_seen_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto key = static_cast<void*>(connection.get());
    const auto conn_it = connections_.find(key);
    if (conn_it != connections_.end()) {
        conn_it->second.last_seen_ms = last_seen_ms;
    }
}

}  // namespace nexus_gate
