#include "services/submission_service.h"

#include <chrono>
#include <stdexcept>

#include "common/judge_task_codec.h"

namespace nexus_gate {

namespace {

using json = nlohmann::json;

int find_column(PGresult* result, const char* column_name) {
    const int column = PQfnumber(result, column_name);
    if (column < 0) {
        throw std::runtime_error(std::string("column not found: ") + column_name);
    }
    return column;
}

}  // namespace

SubmissionService::SubmissionService(PostgresClient* postgres) : postgres_(postgres) {}

void SubmissionService::ensure_schema() {
    if (postgres_ == nullptr || !postgres_->enabled()) {
        return;
    }

    postgres_->exec(
        "CREATE TABLE IF NOT EXISTS submissions ("
        "submission_code VARCHAR(128) PRIMARY KEY,"
        "problem_code VARCHAR(128) NOT NULL,"
        "problem_title TEXT NOT NULL DEFAULT '',"
        "judge_mode VARCHAR(32) NOT NULL,"
        "language VARCHAR(32) NOT NULL,"
        "source_code TEXT NOT NULL DEFAULT '',"
        "route_lane VARCHAR(32) NOT NULL DEFAULT '',"
        "route_queue VARCHAR(128) NOT NULL DEFAULT '',"
        "status VARCHAR(64) NOT NULL DEFAULT 'pending',"
        "score NUMERIC(10,2) NOT NULL DEFAULT 0,"
        "max_score NUMERIC(10,2) NOT NULL DEFAULT 0,"
        "time_used_ms INTEGER,"
        "memory_used_kb INTEGER,"
        "error_message TEXT NOT NULL DEFAULT '',"
        "judge_summary_json JSONB NOT NULL DEFAULT '{}'::jsonb,"
        "created_at_ms BIGINT NOT NULL,"
        "updated_at_ms BIGINT NOT NULL"
        ")");

    postgres_->exec("CREATE INDEX IF NOT EXISTS idx_submissions_created_at "
                    "ON submissions(created_at_ms DESC)");
    postgres_->exec("CREATE INDEX IF NOT EXISTS idx_submissions_problem_code "
                    "ON submissions(problem_code)");
}

nlohmann::json SubmissionService::create_submission(const oj::JudgeTask& task,
                                                   const std::string& route_lane,
                                                   const std::string& route_queue) {
    if (postgres_ == nullptr || !postgres_->enabled()) {
        return json::object();
    }

    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    postgres_->exec_params(
        "INSERT INTO submissions (submission_code, problem_code, problem_title, judge_mode, language, "
        "source_code, route_lane, route_queue, status, created_at_ms, updated_at_ms) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, 'queued', $9::bigint, $9::bigint)",
        {task.submission_id,
         task.question_id,
         task.question_id,
         to_string(task.judge_mode),
         task.language,
         task.code,
         route_lane,
         route_queue,
         std::to_string(now_ms)});

    return get_submission(task.submission_id);
}

nlohmann::json SubmissionService::create_easy_submission(const json& response) {
    if (postgres_ == nullptr || !postgres_->enabled()) {
        return json::object();
    }
    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();

    const auto result = response.value("result", json::object());
    postgres_->exec_params(
        "INSERT INTO submissions (submission_code, problem_code, problem_title, judge_mode, language, "
        "source_code, route_lane, route_queue, status, score, max_score, judge_summary_json, created_at_ms, updated_at_ms) "
        "VALUES ($1, $2, $3, 'easy', 'easy_judger', '', '', '', $4, $5::numeric, $6::numeric, "
        "$7::jsonb, $8::bigint, $8::bigint) "
        "ON CONFLICT (submission_code) DO UPDATE SET status = EXCLUDED.status, score = EXCLUDED.score, "
        "max_score = EXCLUDED.max_score, judge_summary_json = EXCLUDED.judge_summary_json, updated_at_ms = EXCLUDED.updated_at_ms",
        {response.value("submission_id", ""),
         response.value("question_id", ""),
         response.value("question_id", ""),
         result.value("status", result.value("accepted", false) ? "accepted" : "wrong_answer"),
         std::to_string(result.value("score", 0.0)),
         std::to_string(result.value("max_score", 0.0)),
         response.dump(),
         std::to_string(now_ms)});

    return get_submission(response.value("submission_id", ""));
}

void SubmissionService::apply_update(const std::string& submission_id, const json& payload) {
    if (postgres_ == nullptr || !postgres_->enabled() || submission_id.empty()) {
        return;
    }

    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();

    const auto type = payload.value("type", "");
    if (type == "status_update") {
        postgres_->exec_params(
            "UPDATE submissions SET status = $2, judge_summary_json = $3::jsonb, updated_at_ms = $4::bigint "
            "WHERE submission_code = $1",
            {submission_id, payload.value("status", "processing"), payload.dump(), std::to_string(now_ms)});
        return;
    }

    if (type == "final_result") {
        const int status_code = payload.value("overall_status", 8);
        const auto compile_output = payload.contains("compile_output") && !payload.at("compile_output").is_null()
                                        ? payload.at("compile_output").dump()
                                        : std::string();
        postgres_->exec_params(
            "UPDATE submissions SET status = $2, time_used_ms = $3::int, memory_used_kb = $4::int, "
            "error_message = $5, judge_summary_json = $6::jsonb, updated_at_ms = $7::bigint "
            "WHERE submission_code = $1",
            {submission_id,
             map_status_code(status_code),
             std::to_string(payload.value("max_time_ms", 0)),
             std::to_string(payload.value("max_memory_kb", 0)),
             compile_output,
             payload.dump(),
             std::to_string(now_ms)});
    }
}

nlohmann::json SubmissionService::list_submissions(int limit) const {
    if (postgres_ == nullptr || !postgres_->enabled()) {
        return json::array();
    }

    auto result = postgres_->exec_params(
        "SELECT submission_code, problem_code, problem_title, judge_mode, language, route_lane, route_queue, "
        "status, score, max_score, time_used_ms, memory_used_kb, error_message, judge_summary_json, created_at_ms, updated_at_ms "
        "FROM submissions ORDER BY created_at_ms DESC LIMIT $1::int",
        {std::to_string(limit)});

    json rows = json::array();
    const int count = PQntuples(result.get());
    for (int i = 0; i < count; ++i) {
        json row;
        row["submission_id"] = get_value(result.get(), i, "submission_code");
        row["problem_id"] = get_value(result.get(), i, "problem_code");
        row["problem_title"] = get_value(result.get(), i, "problem_title");
        row["judge_mode"] = get_value(result.get(), i, "judge_mode");
        row["language"] = get_value(result.get(), i, "language");
        row["route_lane"] = get_value(result.get(), i, "route_lane");
        row["route_queue"] = get_value(result.get(), i, "route_queue");
        row["status"] = get_value(result.get(), i, "status");
        row["score"] = std::stod(get_value(result.get(), i, "score"));
        row["max_score"] = std::stod(get_value(result.get(), i, "max_score"));
        row["time_used_ms"] = get_nullable_value(result.get(), i, "time_used_ms").has_value()
                                  ? json(std::stoi(*get_nullable_value(result.get(), i, "time_used_ms")))
                                  : json(nullptr);
        row["memory_used_kb"] = get_nullable_value(result.get(), i, "memory_used_kb").has_value()
                                    ? json(std::stoi(*get_nullable_value(result.get(), i, "memory_used_kb")))
                                    : json(nullptr);
        row["error_message"] = get_value(result.get(), i, "error_message");
        row["judge_summary"] = json::parse(get_value(result.get(), i, "judge_summary_json"));
        row["created_at_ms"] = std::stoll(get_value(result.get(), i, "created_at_ms"));
        row["updated_at_ms"] = std::stoll(get_value(result.get(), i, "updated_at_ms"));
        rows.push_back(std::move(row));
    }
    return rows;
}

nlohmann::json SubmissionService::get_submission(const std::string& submission_id) const {
    if (postgres_ == nullptr || !postgres_->enabled()) {
        throw std::runtime_error("postgres is disabled");
    }

    auto result = postgres_->exec_params(
        "SELECT submission_code, problem_code, problem_title, judge_mode, language, source_code, route_lane, "
        "route_queue, status, score, max_score, time_used_ms, memory_used_kb, error_message, "
        "judge_summary_json, created_at_ms, updated_at_ms "
        "FROM submissions WHERE submission_code = $1",
        {submission_id});

    if (PQntuples(result.get()) == 0) {
        throw std::runtime_error("submission not found");
    }

    json row;
    row["submission_id"] = get_value(result.get(), 0, "submission_code");
    row["problem_id"] = get_value(result.get(), 0, "problem_code");
    row["problem_title"] = get_value(result.get(), 0, "problem_title");
    row["judge_mode"] = get_value(result.get(), 0, "judge_mode");
    row["language"] = get_value(result.get(), 0, "language");
    row["source_code"] = get_value(result.get(), 0, "source_code");
    row["route_lane"] = get_value(result.get(), 0, "route_lane");
    row["route_queue"] = get_value(result.get(), 0, "route_queue");
    row["status"] = get_value(result.get(), 0, "status");
    row["score"] = std::stod(get_value(result.get(), 0, "score"));
    row["max_score"] = std::stod(get_value(result.get(), 0, "max_score"));
    row["time_used_ms"] = get_nullable_value(result.get(), 0, "time_used_ms").has_value()
                              ? json(std::stoi(*get_nullable_value(result.get(), 0, "time_used_ms")))
                              : json(nullptr);
    row["memory_used_kb"] = get_nullable_value(result.get(), 0, "memory_used_kb").has_value()
                                ? json(std::stoi(*get_nullable_value(result.get(), 0, "memory_used_kb")))
                                : json(nullptr);
    row["error_message"] = get_value(result.get(), 0, "error_message");
    row["judge_summary"] = json::parse(get_value(result.get(), 0, "judge_summary_json"));
    row["created_at_ms"] = std::stoll(get_value(result.get(), 0, "created_at_ms"));
    row["updated_at_ms"] = std::stoll(get_value(result.get(), 0, "updated_at_ms"));
    return row;
}

std::string SubmissionService::map_status_code(int status_code) const {
    switch (status_code) {
        case 2: return "accepted";
        case 3: return "wrong_answer";
        case 4: return "time_limit_exceeded";
        case 5: return "memory_limit_exceeded";
        case 6: return "runtime_error";
        case 7: return "compilation_error";
        case 8: return "internal_error";
        case 9: return "dangerous_syscall";
        default: return "internal_error";
    }
}

std::string SubmissionService::get_value(PGresult* result, int row, const char* column_name) {
    const int column = find_column(result, column_name);
    if (PQgetisnull(result, row, column) != 0) {
        return {};
    }
    return PQgetvalue(result, row, column);
}

std::optional<std::string> SubmissionService::get_nullable_value(PGresult* result,
                                                                 int row,
                                                                 const char* column_name) {
    const int column = find_column(result, column_name);
    if (PQgetisnull(result, row, column) != 0) {
        return std::nullopt;
    }
    return std::string(PQgetvalue(result, row, column));
}

}  // namespace nexus_gate
