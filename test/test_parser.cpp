#include <iostream>
#include <string>
#include "../src/common/json_serializer.h" // 包含我们最终的序列化头文件

// 使用 using 声明，简化代码
using json = nlohmann::json;

/**
 * @brief 封装了完整的测试逻辑：解析、反序列化、打印
 */
bool run_test(const std::string& test_name, const std::string& json_string) {
    std::cout << "\n--- " << test_name << " ---" << std::endl;
    
    try {
        // 1. 解析 JSON 字符串
        json j = json::parse(json_string);

        // 2. 【核心】反序列化为 C++ 结构体
        //    nlohmann/json 会自动调用我们定义的 from_json 函数
        oj::JudgeTask task = j.get<oj::JudgeTask>();

        // 3. 验证结果
        std::cout << "  Submission ID: " << task.submission_id << std::endl;
        std::cout << "  Mode: " << (task.judge_mode == oj::JudgeMode::Functional ? "Functional" : "ACM") << std::endl;
        std::cout << "  Language: " << task.language << std::endl;
        
        // 验证 RlimitConfig (匹配你的新 struct)
        std::cout << "  CPU Time Limit: " << task.rlimit.max_cpu_limit << " ms" << std::endl;
        std::cout << "  Memory Limit: " << task.rlimit.max_mem_limit << " kb" << std::endl;
        std::cout << "  Stack Limit: " << task.rlimit.max_stack_limit << " kb" << std::endl;
        
        // 验证 testcases_json
        std::cout << "  Testcases JSON: " << task.testcases_json << std::endl;
        
        // 验证 std::optional 字段
        if (task.function_details_json.has_value()) {
            std::cout << "  Function Details: " << *task.function_details_json << std::endl;
        } else {
            std::cout << "  Function Details: [std::nullopt] (null 或 字段不存在)" << std::endl;
        }
        
        return true;

    } catch (json::exception& e) {
        std::cerr << "  !!! JSON 解析失败: " << e.what() << std::endl;
        return false;
    } catch (std::exception& e) {
        std::cerr << "  !!! 发生未知错误: " << e.what() << std::endl;
        return false;
    }
}

int main() {
    // --- 测试用例 1: Functional 模式, 包含 function_details_json ---
    const std::string json_case_1 = R"({
        "submission_id": "sub-12345",
        "question_id": "q-474",
        "judge_mode": "functional",
        "job_type": "submission",
        "language": "cpp",
        "code": "int main() { ... }",
        "rlimit": {
            "max_mem_limit": 262144,
            "max_cpu_limit": 1000,
            "max_time_limit": 1000,
            "max_stack_limit": 16384,
            "max_process_num_limit": 10
        },
        "testcases_json": "[{\"input\":\"1 2\",\"output\":\"3\"}]",
        "function_details_json": "{\"function_name\":\"findMaxForm\", ...}"
    })";
    
    run_test("测试 1: Functional 模式 (有 details)", json_case_1);

    // --- 测试用例 2: ACM 模式, function_details_json 字段 *不存在* ---
    const std::string json_case_2 = R"({
        "submission_id": "sub-67890",
        "question_id": "q-101",
        "judge_mode": "acm",
        "job_type": "submission",
        "language": "rust",
        "code": "fn main() { ... }",
        "rlimit": {
            "max_mem_limit": 131072,
            "max_cpu_limit": 500,
            "max_time_limit": 500,
            "max_stack_limit": 8192,
            "max_process_num_limit": 1
        },
        "testcases_json": "[{\"input\":\"1 2\",\"output\":\"3\"}]"
    })";
    
    run_test("测试 2: ACM 模式 (无 details 字段)", json_case_2);

    // --- 测试用例 3: Functional 模式, function_details_json 值为 *null* ---
    const std::string json_case_3 = R"({
        "submission_id": "sub-abcde",
        "question_id": "q-474",
        "judge_mode": "functional",
        "job_type": "submission",
        "language": "cpp",
        "code": "int main() { ... }",
        "rlimit": {
            "max_mem_limit": 262144,
            "max_cpu_limit": 1000,
            "max_time_limit": 1000,
            "max_stack_limit": 16384,
            "max_process_num_limit": 10
        },
        "testcases_json": "[{\"input\":\"1 2\",\"output\":\"3\"}]",
        "function_details_json": null
    })";

    run_test("测试 3: Functional 模式 (details 为 null)", json_case_3);

    return 0;
}