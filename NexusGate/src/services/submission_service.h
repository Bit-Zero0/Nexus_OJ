#pragma once

#include <optional>
#include <string>

#include "services/postgres_client.h"
#include "utils/json.hpp"

namespace oj {
struct JudgeTask;
}

namespace nexus_gate {

class SubmissionService {
public:
    explicit SubmissionService(PostgresClient* postgres);

    void ensure_schema();
    nlohmann::json create_submission(const oj::JudgeTask& task,
                                     const std::string& route_lane,
                                     const std::string& route_queue);
    nlohmann::json create_easy_submission(const nlohmann::json& response);
    void apply_update(const std::string& submission_id, const nlohmann::json& payload);
    nlohmann::json list_submissions(int limit = 50) const;
    nlohmann::json get_submission(const std::string& submission_id) const;

private:
    std::string map_status_code(int status_code) const;
    static std::string get_value(PGresult* result, int row, const char* column_name);
    static std::optional<std::string> get_nullable_value(PGresult* result, int row, const char* column_name);

    PostgresClient* postgres_;
};

}  // namespace nexus_gate
