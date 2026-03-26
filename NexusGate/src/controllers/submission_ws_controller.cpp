#include "controllers/submission_ws_controller.h"

#include <chrono>
#include <regex>
#include <sstream>

#include "common/app_context.h"
#include "common/config.h"
#include "utils/json.hpp"

namespace nexus_gate {

using json = nlohmann::json;

namespace {

long long now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string make_connection_id() {
    static std::atomic<unsigned long long> counter{1};
    std::ostringstream oss;
    oss << "ws-" << now_ms() << "-" << counter.fetch_add(1);
    return oss.str();
}

std::string extract_submission_id(const std::string& path) {
    static const std::regex pattern(R"(/ws/v1/submission/([^/?]+))");
    std::smatch match;
    if (std::regex_search(path, match, pattern) && match.size() > 1) {
        return match[1].str();
    }
    return {};
}

json make_error_payload(const std::string& code, const std::string& message) {
    return {
        {"event", "error"},
        {"code", code},
        {"message", message},
        {"server_time_ms", now_ms()}};
}

json make_pong_payload() {
    return {
        {"event", "pong"},
        {"server_time_ms", now_ms()}};
}

json make_subscriptions_payload(const std::string& connection_id,
                                const std::vector<std::string>& subscriptions) {
    return {
        {"event", "subscriptions"},
        {"connection_id", connection_id},
        {"subscriptions", subscriptions},
        {"server_time_ms", now_ms()}};
}

std::string require_submission_id(const json& message) {
    if (!message.contains("submission_id") || !message.at("submission_id").is_string()) {
        throw std::runtime_error("submission_id is required");
    }

    const auto submission_id = message.at("submission_id").get<std::string>();
    if (submission_id.empty()) {
        throw std::runtime_error("submission_id must not be empty");
    }
    return submission_id;
}

}  // namespace

void SubmissionWsController::handleNewMessage(const drogon::WebSocketConnectionPtr& wsConnPtr,
                                              std::string&& message,
                                              const drogon::WebSocketMessageType& type) {
    auto& app_ctx = AppContext::instance();
    app_ctx.submission_hub().touch(wsConnPtr, now_ms());

    if (type == drogon::WebSocketMessageType::Ping) {
        return;
    }

    if (type == drogon::WebSocketMessageType::Pong) {
        return;
    }

    if (type != drogon::WebSocketMessageType::Text) {
        return;
    }

    if (message == "ping") {
        wsConnPtr->send(make_pong_payload().dump());
        return;
    }

    try {
        const auto payload = json::parse(message);
        if (!payload.contains("action") || !payload.at("action").is_string()) {
            wsConnPtr->send(make_error_payload("INVALID_MESSAGE", "action is required").dump());
            return;
        }

        const auto action = payload.at("action").get<std::string>();
        const auto& gate_config = ConfigManager::instance().gate();

        if (action == "ping" || action == "heartbeat") {
            wsConnPtr->send(make_pong_payload().dump());
            return;
        }

        if (action == "subscriptions") {
            wsConnPtr->send(make_subscriptions_payload(app_ctx.submission_hub().connection_id(wsConnPtr),
                                                       app_ctx.submission_hub().list_subscriptions(wsConnPtr))
                                .dump());
            return;
        }

        if (action == "subscribe") {
            const auto submission_id = require_submission_id(payload);
            const auto result = app_ctx.submission_hub().subscribe(
                submission_id, wsConnPtr, gate_config.ws_max_subscriptions);
            if (!result.ok) {
                wsConnPtr->send(make_error_payload(result.code, "subscribe failed").dump());
                return;
            }

            wsConnPtr->send(json{{"event", "subscribed"},
                                 {"connection_id", app_ctx.submission_hub().connection_id(wsConnPtr)},
                                 {"submission_id", submission_id},
                                 {"subscription_count", result.total_subscriptions},
                                 {"server_time_ms", now_ms()}}
                                .dump());
            return;
        }

        if (action == "unsubscribe") {
            const auto submission_id = require_submission_id(payload);
            const auto result = app_ctx.submission_hub().unsubscribe(submission_id, wsConnPtr);
            if (!result.ok) {
                wsConnPtr->send(make_error_payload(result.code, "unsubscribe failed").dump());
                return;
            }

            wsConnPtr->send(json{{"event", "unsubscribed"},
                                 {"connection_id", app_ctx.submission_hub().connection_id(wsConnPtr)},
                                 {"submission_id", submission_id},
                                 {"subscription_count", result.total_subscriptions},
                                 {"server_time_ms", now_ms()}}
                                .dump());
            return;
        }

        if (action == "restore") {
            if (!payload.contains("subscriptions") || !payload.at("subscriptions").is_array()) {
                wsConnPtr->send(make_error_payload("INVALID_MESSAGE", "subscriptions array is required").dump());
                return;
            }

            json restored = json::array();
            json skipped = json::array();
            for (const auto& item : payload.at("subscriptions")) {
                if (!item.is_string() || item.get<std::string>().empty()) {
                    skipped.push_back({{"submission_id", item}, {"code", "INVALID_SUBMISSION_ID"}});
                    continue;
                }
                const auto submission_id = item.get<std::string>();
                const auto result = app_ctx.submission_hub().subscribe(
                    submission_id, wsConnPtr, gate_config.ws_max_subscriptions);
                if (result.ok) {
                    restored.push_back(submission_id);
                } else {
                    skipped.push_back({{"submission_id", submission_id}, {"code", result.code}});
                }
            }

            wsConnPtr->send(json{{"event", "restored"},
                                 {"connection_id", app_ctx.submission_hub().connection_id(wsConnPtr)},
                                 {"restored", restored},
                                 {"skipped", skipped},
                                 {"subscriptions", app_ctx.submission_hub().list_subscriptions(wsConnPtr)},
                                 {"server_time_ms", now_ms()}}
                                .dump());
            return;
        }

        wsConnPtr->send(make_error_payload("UNKNOWN_ACTION", "unsupported action").dump());
    } catch (const std::exception& ex) {
        wsConnPtr->send(make_error_payload("INVALID_MESSAGE", ex.what()).dump());
    }
}

void SubmissionWsController::handleNewConnection(const drogon::HttpRequestPtr& req,
                                                 const drogon::WebSocketConnectionPtr& wsConnPtr) {
    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_ws(req)) {
        wsConnPtr->send(make_error_payload("UNAUTHORIZED", "unauthorized").dump());
        wsConnPtr->shutdown();
        return;
    }

    if (!ctx.rate_limiter().allow(ctx.auth().extract_client_key(req) + ":ws")) {
        wsConnPtr->send(make_error_payload("RATE_LIMITED", "rate_limited").dump());
        wsConnPtr->shutdown();
        return;
    }

    const auto connection_id = make_connection_id();
    ctx.submission_hub().register_connection(wsConnPtr, connection_id);
    ctx.submission_hub().touch(wsConnPtr, now_ms());

    const auto& gate_config = ConfigManager::instance().gate();
    wsConnPtr->send(json{{"event", "hello"},
                         {"connection_id", connection_id},
                         {"heartbeat_interval_sec", gate_config.ws_heartbeat_interval_sec},
                         {"max_subscriptions", gate_config.ws_max_subscriptions},
                         {"recovery_hint", "Reconnect then send action=restore with previous subscriptions"},
                         {"server_time_ms", now_ms()},
                         {"subscriptions", json::array()}}
                            .dump());

    const auto submission_id = extract_submission_id(req->path());
    if (!submission_id.empty()) {
        const auto result = ctx.submission_hub().subscribe(
            submission_id, wsConnPtr, gate_config.ws_max_subscriptions);
        if (!result.ok) {
            wsConnPtr->send(make_error_payload(result.code, "subscribe failed").dump());
            wsConnPtr->shutdown();
            return;
        }

        wsConnPtr->send(json{{"event", "subscribed"},
                             {"connection_id", connection_id},
                             {"submission_id", submission_id},
                             {"subscription_count", result.total_subscriptions},
                             {"server_time_ms", now_ms()}}
                            .dump());
    }
}

void SubmissionWsController::handleConnectionClosed(const drogon::WebSocketConnectionPtr& wsConnPtr) {
    AppContext::instance().submission_hub().unsubscribe(wsConnPtr);
}

}  // namespace nexus_gate
