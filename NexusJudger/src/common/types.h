#pragma once
#include <string>
#include <vector>
#include <optional>
#include "../utils/file_utils.h"

namespace oj{

enum class JobType {
    Submission,           // 正式提交 (结果需要存入 submissions 表)
    CustomTest            // 自定义测试 (结果需要临时返回)
};

enum class JudgeMode {
    ACM,
    Functional
};

enum class JudgeMethod {
    Normal,              // 1. 普通模式
    SPJ                      // 3. 特判模式 (调用外部程序)
};

struct JudgeConfig {
    // --- 预处理阶段 ---
    bool ignore_whitespace = true; // 默认开启：像 cin >> 那样忽略所有空白字符(空格/换行/制表符)
    bool ignore_case = false;      // 是否忽略大小写 (e.g. "Yes" == "yes")
    
    // --- 变换阶段 ---
    bool is_unordered = false;     // 是否忽略顺序 (将对元素进行排序后对比)

    // 是否开启 Token 模式 (按空格/换行切分)
    // 如果开启，字符串会被切分为 vector<string>，用于后续的浮点或无序比对
    bool is_token_mode = false;
    
    // --- 比较阶段 ---
    bool is_float = false;         // 是否作为浮点数对比
    double float_epsilon = 0.0;    // 浮点误差范围 (e.g. 1e-6)
};


enum class JudgeStatus {
    Pending,              // 0. 等待中 (仅在数据库中，Judger 不会返回)
    Judging,              // 1. 评测中 (仅在数据库中，Judger 不会返回)
    
    // 最终状态
    Accepted,             // 2. 答案正确
    WrongAnswer,          // 3. 答案错误
    TimeLimitExceeded,    // 4. 超出时间限制
    MemoryLimitExceeded,  // 5. 超出内存限制
    RuntimeError,         // 6. 运行时错误 (如段错误, 非 0 退出)
    CompilationError,     // 7. 编译失败
    InternalError,         // 8. 评测系统内部错误 (如 Judger 崩溃)
    DangerousSyscall      // 9. 危险系统调用
};



struct RlimitConfig {
    size_t max_mem_limit_mb;
    size_t max_time_limit_sec;
    size_t max_stack_limit_mb;
    size_t max_process_num_limit;
    size_t max_fd_num_limit;
    size_t max_cpu_time;
};



struct JudgeTask{
    JudgeMode judge_mode; // Acm or Functional
    JobType job_type;  // submission or customTest
    std::string submission_id;
    std::string question_id;
    std::string code;
    std::string language;
    RlimitConfig rlimit;
    std::string testcases_json;

    // Functional 模式所需的“元数据” (可选)
    // 之前这个也需要 Judger 去 DB 查，现在 api_server 必须一起打包进来
    // Judger 的 CodeGenerator 会解析这个 JSON 来生成 main 文件
    std::optional<std::string> function_details_json;
    JudgeMethod judge_method = JudgeMethod::Normal;

    JudgeConfig judge_config;
    std::optional<std::string> spj_source_code;
    std::optional<std::string> spj_language; //e.g. python3 , cpp 
};



struct AcmTestCase {
    std::string input;
    std::string output;
    //std::string err_output;
};

/**
 * @brief 单个测试用例的运行结果
 */
struct SingleTestResult {
    JudgeStatus status;
    int time_ms;
    int memory_kb;
    int exit_code;
    std::string stdout_output;
    std::string stderr_output;

    fs::path temp_root = "../tmp"; // for test
public:
    // for test
    std::string get_output(const std::string& submission){
        return FileUtils::read_file(temp_root / submission / "output.txt");
    }
    std::string get_errput(const std::string& submission){
        return FileUtils::read_file(temp_root / submission / "err.txt");
    }

};

/**
 * @brief Judger 最终返回的完整评测报告
 */
struct JudgeReport {
    std::string job_id; // 对应 JudgeTask 中的 submission_id
    JudgeStatus overall_status;
    std::optional<std::string> compile_output;
    std::vector<SingleTestResult> test_results;
    int max_time_ms = 0;
    int max_memory_kb = 0;
};


}