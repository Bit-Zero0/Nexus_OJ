#include "controllers/judge_controller.h"

#include <json/json.h>

#include <drogon/drogon.h>

#include "common/app_context.h"
#include "common/config.h"
#include "common/judge_task_codec.h"

namespace nexus_gate {

namespace {

using json = nlohmann::json;

size_t to_limit_mb(long long memory_limit_kb) {
    if (memory_limit_kb <= 0) {
        return 256;
    }
    return static_cast<size_t>((memory_limit_kb + 1023) / 1024);
}

size_t to_limit_sec(long long time_limit_ms) {
    if (time_limit_ms <= 0) {
        return 2;
    }
    return static_cast<size_t>((time_limit_ms + 999) / 1000);
}

json parse_request_json(const drogon::HttpRequestPtr& req) {
    const auto json_object = req->getJsonObject();
    if (!json_object) {
        throw std::runtime_error("invalid_json");
    }

    Json::StreamWriterBuilder builder;
    return json::parse(Json::writeString(builder, *json_object));
}

drogon::HttpResponsePtr make_json_response(const nlohmann::json& body,
                                           drogon::HttpStatusCode status = drogon::k200OK) {
    auto response = drogon::HttpResponse::newHttpResponse();
    response->setStatusCode(status);
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    response->setBody(body.dump());
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
    response->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    return response;
}

oj::JudgeTask build_task_from_problem(const json& body, const json& problem) {
    oj::JudgeTask task;
    task.submission_id = body.value("submission_id", generate_submission_id());
    task.question_id = problem.at("problem_id").get<std::string>();
    task.code = body.contains("source_code") ? body.at("source_code").get<std::string>()
                                             : body.at("code").get<std::string>();
    task.language = body.at("language").get<std::string>();
    task.job_type = oj::JobType::Submission;
    task.judge_method = oj::JudgeMethod::Normal;

    const auto mode = problem.at("judge_mode").get<std::string>();
    task.judge_mode = mode == "functional" ? oj::JudgeMode::Functional : oj::JudgeMode::ACM;
    task.testcases_json = problem.value("testcases", json::array()).dump();

    long long memory_limit_kb = 51200;
    long long time_limit_ms = 1000;
    if (task.language == "python") {
        memory_limit_kb = 102400;
        time_limit_ms = 2000;
    }
    if (problem.contains("resource_limits") && problem.at("resource_limits").is_object() &&
        problem.at("resource_limits").contains(task.language)) {
        const auto& limits = problem.at("resource_limits").at(task.language);
        if (limits.is_object()) {
            memory_limit_kb = limits.value("memory_limit_kb", memory_limit_kb);
            time_limit_ms = limits.value("time_limit_ms", time_limit_ms);
        }
    }
    if (body.contains("memory_limit_mb")) {
        task.rlimit.max_mem_limit_mb = static_cast<size_t>(body.value("memory_limit_mb", 256));
    } else {
        task.rlimit.max_mem_limit_mb = to_limit_mb(memory_limit_kb);
    }
    if (body.contains("time_limit_sec")) {
        task.rlimit.max_time_limit_sec = static_cast<size_t>(body.value("time_limit_sec", 2));
    } else {
        task.rlimit.max_time_limit_sec = to_limit_sec(time_limit_ms);
    }
    task.rlimit.max_stack_limit_mb = 256;
    task.rlimit.max_process_num_limit = 16;
    task.rlimit.max_fd_num_limit = 128;
    task.rlimit.max_cpu_time = task.rlimit.max_time_limit_sec;

    if (problem.contains("function_details_json")) {
        task.function_details_json = problem.at("function_details_json").dump();
    }
    if (problem.value("judge_method", "normal") == "spj") {
        task.judge_method = oj::JudgeMethod::SPJ;
    }
    if (problem.contains("judge_config")) {
        task.judge_config = problem.at("judge_config").get<oj::JudgeConfig>();
    }
    if (problem.contains("spj_source_code")) {
        task.spj_source_code = problem.at("spj_source_code").get<std::string>();
    }
    if (problem.contains("spj_language")) {
        task.spj_language = problem.at("spj_language").get<std::string>();
    }
    return task;
}

RouteDecision apply_problem_queue_override(const json& problem,
                                           const RouteDecision& original) {
    const auto& rabbitmq = ConfigManager::instance().rabbitmq();
    const auto queue = problem.value("judge_queue", "");
    if (queue == "fast") {
        return RouteDecision{"fast", rabbitmq.fast_queue_name, rabbitmq.fast_routing_key, "problem_queue_override_fast", false};
    }
    if (queue == "heavy") {
        return RouteDecision{"heavy", rabbitmq.heavy_queue_name, rabbitmq.heavy_routing_key, "problem_queue_override_heavy", false};
    }
    if (queue == "normal") {
        return RouteDecision{"normal", rabbitmq.normal_queue_name, rabbitmq.normal_routing_key, "problem_queue_override_normal", false};
    }
    return original;
}

}  // namespace

void JudgeController::submit(const drogon::HttpRequestPtr& req,
                             std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }

    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return;
    }

    if (!ctx.rate_limiter().allow(ctx.auth().extract_client_key(req))) {
        callback(make_json_response({{"error", "rate_limited"}}, drogon::k429TooManyRequests));
        return;
    }

    try {
        const auto request_body = parse_request_json(req);
        oj::JudgeTask task;
        json problem = json::object();
        if (request_body.contains("problem_id")) {
            problem = ctx.problem_service().get_problem(request_body.at("problem_id").get<std::string>());
            task = build_task_from_problem(request_body, problem);
        } else {
            task = parse_judge_task(request_body);
        }
        const auto payload = serialize_judge_task(task).dump();
        const auto cluster_snapshot = ctx.cluster_monitor().snapshot();
        auto decision = ctx.task_router().route(task, cluster_snapshot);
        if (!problem.empty()) {
            decision = apply_problem_queue_override(problem, decision);
        }
        if (!ctx.publisher().publish(payload, decision.queue_name, decision.routing_key)) {
            callback(make_json_response({{"error", "mq_publish_failed"}}, drogon::k503ServiceUnavailable));
            return;
        }
        try {
            ctx.submission_service().create_submission(task, decision.lane, decision.queue_name);
        } catch (...) {
        }

        callback(make_json_response(
            {{"ok", true},
             {"submission_id", task.submission_id},
             {"queue", decision.queue_name},
             {"routing_key", decision.routing_key},
             {"route_lane", decision.lane},
             {"route_reason", decision.reason},
             {"route_degraded", decision.degraded}},
            drogon::k202Accepted));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void JudgeController::cluster_stats(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }

    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return;
    }

    if (!ctx.rate_limiter().allow(ctx.auth().extract_client_key(req))) {
        callback(make_json_response({{"error", "rate_limited"}}, drogon::k429TooManyRequests));
        return;
    }

    callback(make_json_response(ctx.cluster_monitor().snapshot()));
}

void JudgeController::easy_submit(const drogon::HttpRequestPtr& req,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }

    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return;
    }

    if (!ctx.rate_limiter().allow(ctx.auth().extract_client_key(req))) {
        callback(make_json_response({{"error", "rate_limited"}}, drogon::k429TooManyRequests));
        return;
    }

    try {
        const auto request_body = parse_request_json(req);
        json judge_request = request_body;
        if (request_body.contains("problem_id")) {
            const auto problem = ctx.problem_service().get_problem(request_body.at("problem_id").get<std::string>());
            const auto easy_problem = problem.value("easy_judger", json::object());
            if (!easy_problem.is_object()) {
                throw std::runtime_error("easy problem config is invalid");
            }
            if (!request_body.contains("answer")) {
                throw std::runtime_error("answer is required");
            }
            judge_request = {
                {"submission_id", request_body.value("submission_id", generate_submission_id())},
                {"question_id", problem.at("problem_id")},
                {"question_type", easy_problem.at("question_type")},
                {"answer", request_body.at("answer")},
                {"standard_answer", easy_problem.at("standard_answer")},
                {"metadata", easy_problem.value("metadata", json::object())},
            };
        }
        auto result = ctx.easy_judger().judge(judge_request);
        const bool published = ctx.redis_publisher().publish_submission_update(
            result.submission_id, ctx.easy_judger().build_submission_update(result).dump());

        auto response = ctx.easy_judger().build_http_response(result);
        response["update_published"] = published;
        try {
            ctx.submission_service().create_easy_submission(response);
        } catch (...) {
        }
        callback(make_json_response(response, drogon::k200OK));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void JudgeController::list_submissions(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }

    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return;
    }

    try {
        callback(make_json_response(
            {{"ok", true}, {"submissions", ctx.submission_service().list_submissions()}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k400BadRequest));
    }
}

void JudgeController::get_submission(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                                     const std::string& submission_id) {
    if (req->getMethod() == drogon::Options) {
        callback(make_json_response({{"ok", true}}));
        return;
    }

    auto& ctx = AppContext::instance();
    if (!ctx.auth().authorize_http(req)) {
        callback(make_json_response({{"error", "unauthorized"}}, drogon::k401Unauthorized));
        return;
    }

    try {
        callback(make_json_response(
            {{"ok", true}, {"submission", ctx.submission_service().get_submission(submission_id)}}));
    } catch (const std::exception& ex) {
        callback(make_json_response({{"error", ex.what()}}, drogon::k404NotFound));
    }
}

}  // namespace nexus_gate
