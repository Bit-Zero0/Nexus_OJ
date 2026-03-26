#pragma once

#include <chrono>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

#include "common/json_serializer.h"

namespace nexus_gate {

using json = nlohmann::json;

inline std::string to_string(oj::JudgeMode mode) {
    switch (mode) {
        case oj::JudgeMode::ACM:
            return "acm";
        case oj::JudgeMode::Functional:
            return "functional";
    }
    return "acm";
}

inline std::string to_string(oj::JobType type) {
    switch (type) {
        case oj::JobType::Submission:
            return "submission";
        case oj::JobType::CustomTest:
            return "customTest";
    }
    return "submission";
}

inline std::string to_string(oj::JudgeMethod method) {
    switch (method) {
        case oj::JudgeMethod::Normal:
            return "normal";
        case oj::JudgeMethod::SPJ:
            return "spj";
    }
    return "normal";
}

inline std::string generate_submission_id() {
    static thread_local std::mt19937_64 rng(std::random_device{}());
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();
    std::uniform_int_distribution<unsigned long long> dist(0, 0xFFFFFFFFULL);
    std::ostringstream oss;
    oss << "sub-" << now << "-" << std::hex << dist(rng);
    return oss.str();
}

inline json serialize_judge_task(const oj::JudgeTask& task) {
    json j;
    j["submission_id"] = task.submission_id;
    j["question_id"] = task.question_id;
    j["judge_mode"] = to_string(task.judge_mode);
    j["job_type"] = to_string(task.job_type);
    j["language"] = task.language;
    j["code"] = task.code;
    j["rlimit"] = task.rlimit;
    j["testcases_json"] = task.testcases_json;
    j["judge_config"] = task.judge_config;
    j["judge_method"] = to_string(task.judge_method);

    if (task.function_details_json.has_value()) {
        j["function_details_json"] = *task.function_details_json;
    }
    if (task.spj_source_code.has_value()) {
        j["spj_source_code"] = *task.spj_source_code;
    }
    if (task.spj_language.has_value()) {
        j["spj_language"] = *task.spj_language;
    }

    return j;
}

inline oj::JudgeTask parse_judge_task(json body) {
    if (!body.contains("submission_id") || body["submission_id"].is_null() ||
        !body["submission_id"].is_string() || body["submission_id"].get<std::string>().empty()) {
        body["submission_id"] = generate_submission_id();
    }

    auto task = body.get<oj::JudgeTask>();

    if (task.submission_id.empty()) {
        throw std::runtime_error("submission_id must not be empty");
    }
    if (task.question_id.empty()) {
        throw std::runtime_error("question_id must not be empty");
    }
    if (task.language.empty()) {
        throw std::runtime_error("language must not be empty");
    }
    if (task.code.empty()) {
        throw std::runtime_error("code must not be empty");
    }

    return task;
}

}  // namespace nexus_gate
