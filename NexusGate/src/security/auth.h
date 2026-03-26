#pragma once

#include <string>

#include <drogon/HttpRequest.h>

#include "common/config.h"

namespace nexus_gate {

class AuthService {
public:
    explicit AuthService(const GateConfig& config);

    bool authorize_http(const drogon::HttpRequestPtr& req) const;
    bool authorize_ws(const drogon::HttpRequestPtr& req) const;
    std::string extract_client_key(const drogon::HttpRequestPtr& req) const;

private:
    bool authorize_token(const std::string& token) const;
    std::string resolve_token(const drogon::HttpRequestPtr& req) const;

    bool enabled_;
    std::string token_;
};

}  // namespace nexus_gate
