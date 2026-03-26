#include "security/auth.h"

#include <algorithm>

namespace nexus_gate {

AuthService::AuthService(const GateConfig& config)
    : enabled_(config.enable_auth), token_(config.auth_token) {}

bool AuthService::authorize_http(const drogon::HttpRequestPtr& req) const {
    if (!enabled_) {
        return true;
    }
    return authorize_token(resolve_token(req));
}

bool AuthService::authorize_ws(const drogon::HttpRequestPtr& req) const {
    if (!enabled_) {
        return true;
    }
    return authorize_token(resolve_token(req));
}

std::string AuthService::extract_client_key(const drogon::HttpRequestPtr& req) const {
    const auto token = resolve_token(req);
    if (!token.empty()) {
        return "token:" + token;
    }
    return "ip:" + req->peerAddr().toIp();
}

bool AuthService::authorize_token(const std::string& token) const {
    return !token_.empty() && token == token_;
}

std::string AuthService::resolve_token(const drogon::HttpRequestPtr& req) const {
    auto auth_header = req->getHeader("Authorization");
    if (!auth_header.empty()) {
        constexpr char bearer_prefix[] = "Bearer ";
        if (auth_header.rfind(bearer_prefix, 0) == 0) {
            return auth_header.substr(sizeof(bearer_prefix) - 1);
        }
        return auth_header;
    }

    const auto token = req->getParameter("token");
    if (!token.empty()) {
        return token;
    }

    return {};
}

}  // namespace nexus_gate
