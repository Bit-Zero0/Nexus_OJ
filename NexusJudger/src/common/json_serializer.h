#pragma once
#include "types.h"
#include "../utils/json.hpp"
#include "../common/types.h"


using json = nlohmann::json;
using namespace oj;



namespace nlohmann {
    template <typename T>
    struct adl_serializer<std::optional<T>> {
        /**
         * @brief 从 JSON 转换为 std::optional<T>
         */
        static void from_json(const json& j, std::optional<T>& opt) {
            if (j.is_null()) {
                // 如果 JSON 值是 "null"，则 optional 为空
                opt = std::nullopt;
            } else {
                // 否则，尝试将 JSON 值转换为 T 类型
                opt = j.get<T>();
            }
        }

        /**
         * @brief (可选) 从 std::optional<T> 转换为 JSON
         */
        static void to_json(json& j, const std::optional<T>& opt) {
            if (opt.has_value()) {
                j = *opt; // 如果 optional 有值, 则转换为该值
            } else {
                j = nullptr; // 如果 optional 为空, 则转换为 "null"
            }
        }
    };
} // namespace nlohmann



namespace oj{

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    JudgeConfig, 
    ignore_whitespace, 
    ignore_case,
    is_token_mode,
    is_unordered,
    is_float,
    float_epsilon
)
    
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    RlimitConfig,
    max_mem_limit_mb,
    max_time_limit_sec,
    max_stack_limit_mb,
    max_process_num_limit,
    max_fd_num_limit,
    max_cpu_time
)

inline void from_json(const json& j , oj::JudgeMode& mode){
    const std::string& s = j.get<std::string>();
    if(s == "acm"){
        mode = oj::JudgeMode::ACM;
    }else if(s == "functional"){
        mode  = oj::JudgeMode::Functional;
    }
    else
        throw std::runtime_error("error judge mode");
}

inline void from_json(const json& j, oj::JudgeMethod& method) {
    const std::string& s = j.get<std::string>();
    if (s == "normal") {
        method = oj::JudgeMethod::Normal;
    } else if (s == "spj") {
        method = oj::JudgeMethod::SPJ;
    } else {
        throw std::runtime_error("error judge method");
    }
}


inline void from_json(const json& j, JudgeTask& task) {
    // --- 必须的字段 ---
    j.at("submission_id").get_to(task.submission_id);
    j.at("question_id").get_to(task.question_id);
    j.at("judge_mode").get_to(task.judge_mode); // 这会调用上面的 JudgeMode from_json
    j.at("job_type").get_to(task.job_type);
    j.at("language").get_to(task.language);
    j.at("code").get_to(task.code);
    j.at("rlimit").get_to(task.rlimit);       // 这会调用上面的 RlimitConfig from_json
    j.at("testcases_json").get_to(task.testcases_json);

    // --- 可选字段 (std::optional) ---
    // 这是 nlohmann 库的优雅之处：
    // 如果字段存在且不为 null，它会被赋给 std::optional
    // 如果字段不存在，std::optional 保持为空 (std::nullopt)
    if (j.contains("function_details_json")) {
        // 2. 如果存在, 使用 get<std::optional<std::string>>()
        //    这个 get<>() 会自动处理 "null" 值, 将其转换为空的 optional (std::nullopt)
        j.at("function_details_json").get_to(task.function_details_json);
    }

    if (j.contains("judge_config")) {
        j.at("judge_config").get_to(task.judge_config);
    }

    if (j.contains("judge_method")) {
        j.at("judge_method").get_to(task.judge_method);
    }

    if (j.contains("spj_source_code")) {
        j.at("spj_source_code").get_to(task.spj_source_code);
    }

    if (j.contains("spj_language")) {
        j.at("spj_language").get_to(task.spj_language);
    }
}

inline void from_json(const json& j, oj::JobType& type) {
    const std::string& s = j.get<std::string>();
    // (请确保这里的字符串与你 test_parser.cpp 中的一致)
    if (s == "submission") { 
        type = oj::JobType::Submission;
    } else if (s == "customTest") { 
        type = oj::JobType::CustomTest;
    } else {
        throw std::runtime_error("error job type");
    }
}

//NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AcmTestCase, input, output , err_output)

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(AcmTestCase, input, output)

// --- Result Pushing Serializers ---

inline void to_json(json& j, const JudgeStatus& s) {
    j = static_cast<int>(s);
}

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    SingleTestResult,
    status,
    time_ms,
    memory_kb,
    exit_code,
    stdout_output,
    stderr_output
)

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(
    JudgeReport,
    job_id,
    overall_status,
    compile_output,
    test_results,
    max_time_ms,
    max_memory_kb
)


}
