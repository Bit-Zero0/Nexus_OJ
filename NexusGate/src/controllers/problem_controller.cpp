#include "controllers/problem_controller.h"

#include <json/json.h>

#include <drogon/drogon.h>

#include "common/app_context.h"

namespace nexus_gate {

namespace {

using json = nlohmann::json;

json parse_request_json(const drogon::HttpRequestPtr& req) {
    const auto json_object = req->getJsonObject();
    if (!json_object) {
        throw std::runtime_error("invalid_json");
    }

    Json::StreamWriterBuilder builder;
    return json::parse(Json::writeString(builder, *json_object));
}

drogon::HttpResponsePtr make_json_response(const json& body,
                                           drogon::HttpStatusCode status = drogon::k200OK) {
    auto response = drogon::HttpResponse::newHttpResponse();
    response->setStatusCode(status);
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    response->setBody(body.dump());
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
    response->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
    return response;
}

bool guard_common(const drogon::HttpRequestPtr& req,
                  std::function<void(const drogon::HttpResponsePtr&)>& callback) {
    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return false;
    }

    if (!ctx.rate_limiter().allow(ctx.auth().extract_client_key(req))) {
        callback(make_json_response({{"error", "rate_limited"}}, drogon::k429TooManyRequests));
        return false;
    }

    return true;
}

}  // namespace

void ProblemController::list_problems(const drogon::HttpRequestPtr& req,
                                      std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        callback(make_json_response({{"ok", true}, {"problems", AppContext::instance().problem_service().list_problems()}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void ProblemController::create_problem(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        auto problem = AppContext::instance().problem_service().create_problem(parse_request_json(req));
        callback(make_json_response({{"ok", true}, {"problem", problem}}, drogon::k201Created));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void ProblemController::get_problem(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                                    const std::string& problem_id) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        callback(make_json_response({{"ok", true}, {"problem", AppContext::instance().problem_service().get_problem(problem_id)}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k404NotFound));
    }
}

void ProblemController::update_problem(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                                       const std::string& problem_id) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        auto problem = AppContext::instance().problem_service().update_problem(problem_id, parse_request_json(req));
        callback(make_json_response({{"ok", true}, {"problem", problem}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void ProblemController::update_testcases(const drogon::HttpRequestPtr& req,
                                         std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                                         const std::string& problem_id) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        auto problem = AppContext::instance().problem_service().update_testcases(problem_id, parse_request_json(req));
        callback(make_json_response({{"ok", true}, {"problem", problem}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void ProblemController::validate_problem(const drogon::HttpRequestPtr& req,
                                         std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }
    if (!guard_common(req, callback)) {
        return;
    }

    try {
        callback(make_json_response(AppContext::instance().problem_service().validate_problem(parse_request_json(req))));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

}  // namespace nexus_gate
