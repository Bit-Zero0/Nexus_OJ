#pragma once

#include <drogon/HttpController.h>

namespace nexus_gate {

class ProblemController : public drogon::HttpController<ProblemController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ProblemController::list_problems, "/api/v1/problems", drogon::Get, drogon::Options);
    ADD_METHOD_TO(ProblemController::create_problem, "/api/v1/problems", drogon::Post, drogon::Options);
    ADD_METHOD_TO(ProblemController::get_problem, "/api/v1/problems/{1}", drogon::Get, drogon::Options);
    ADD_METHOD_TO(ProblemController::update_problem, "/api/v1/problems/{1}", drogon::Put, drogon::Options);
    ADD_METHOD_TO(ProblemController::update_testcases, "/api/v1/problems/{1}/testcases", drogon::Post, drogon::Options);
    ADD_METHOD_TO(ProblemController::validate_problem, "/api/v1/problems/validate", drogon::Post, drogon::Options);
    METHOD_LIST_END

    void list_problems(const drogon::HttpRequestPtr& req,
                       std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create_problem(const drogon::HttpRequestPtr& req,
                        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void get_problem(const drogon::HttpRequestPtr& req,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                     const std::string& problem_id);
    void update_problem(const drogon::HttpRequestPtr& req,
                        std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                        const std::string& problem_id);
    void update_testcases(const drogon::HttpRequestPtr& req,
                          std::function<void(const drogon::HttpResponsePtr&)>&& callback,
                          const std::string& problem_id);
    void validate_problem(const drogon::HttpRequestPtr& req,
                          std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace nexus_gate
