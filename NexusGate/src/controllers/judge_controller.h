#pragma once

#include <drogon/HttpController.h>

namespace nexus_gate {

class JudgeController : public drogon::HttpController<JudgeController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(JudgeController::submit, "/api/v1/judge/submit", drogon::Post, drogon::Options);
    ADD_METHOD_TO(JudgeController::cluster_stats, "/api/v1/cluster/stats", drogon::Get, drogon::Options);
    ADD_METHOD_TO(JudgeController::easy_submit, "/api/v1/easy-judge/submit", drogon::Post, drogon::Options);
    ADD_METHOD_TO(JudgeController::list_submissions, "/api/v1/submissions", drogon::Get, drogon::Options);
    ADD_METHOD_TO(JudgeController::get_submission, "/api/v1/submissions/{1}", drogon::Get, drogon::Options);
    METHOD_LIST_END

    void submit(const drogon::HttpRequestPtr& req,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void cluster_stats(const drogon::HttpRequestPtr& req,
                       std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void easy_submit(const drogon::HttpRequestPtr& req,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void list_submissions(const drogon::HttpRequestPtr& req,
                          std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void get_submission(const drogon::HttpRequestPtr& req,
                        std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                        const std::string& submission_id);
};

}  // namespace nexus_gate
