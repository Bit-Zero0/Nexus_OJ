#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "common/config.h"
#include "services/postgres_client.h"
#include "services/easy_judger.h"
#include "utils/json.hpp"

namespace nexus_gate {

class ProblemService {
public:
    ProblemService(const ProblemConfig& config,
                   const EasyJudger& easy_judger,
                   PostgresClient* postgres = nullptr);

    nlohmann::json create_problem(const nlohmann::json& request);
    nlohmann::json update_problem(const std::string& problem_id, const nlohmann::json& request);
    nlohmann::json update_testcases(const std::string& problem_id, const nlohmann::json& request);
    nlohmann::json validate_problem(const nlohmann::json& request) const;
    nlohmann::json list_problems() const;
    nlohmann::json get_problem(const std::string& problem_id) const;
    bool postgres_enabled() const;

private:
    nlohmann::json normalize_problem(const std::string* forced_problem_id,
                                     const nlohmann::json& request,
                                     bool require_existing) const;
    nlohmann::json validate_testcases(const std::string& judge_mode, const nlohmann::json& request) const;
    nlohmann::json validate_easy_problem(const nlohmann::json& request) const;
    nlohmann::json normalize_function_details(const nlohmann::json& value) const;
    nlohmann::json normalize_judge_config(const nlohmann::json& value) const;
    nlohmann::json normalize_resource_limits(const nlohmann::json& request,
                                            const nlohmann::json& languages) const;
    std::string ensure_problem_id(const nlohmann::json& request) const;
    std::string generate_problem_id() const;
    std::string ensure_mode(const nlohmann::json& request) const;
    std::string ensure_string(const nlohmann::json& request, const char* key) const;
    std::string slugify(const std::string& value) const;
    void ensure_schema();
    void seed_database_if_empty();
    std::filesystem::path problem_path(const std::string& problem_id) const;
    nlohmann::json save_problem(const nlohmann::json& problem) const;
    nlohmann::json load_problem(const std::string& problem_id) const;
    bool problem_exists(const std::string& problem_id) const;
    void delete_problem(const std::string& problem_id) const;
    nlohmann::json save_problem_db(const nlohmann::json& problem) const;
    nlohmann::json load_problem_db(const std::string& problem_id) const;

    ProblemConfig config_;
    const EasyJudger& easy_judger_;
    PostgresClient* postgres_;
};

}  // namespace nexus_gate
