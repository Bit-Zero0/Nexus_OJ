#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>

#include "../src/common/types.h"
#include "../src/utils/file_utils.h"
#include "../src/execution/sandbox_runner.h"
#include "../src/core/functional_handler.h"
#include "../src/utils/json.hpp"

using json = nlohmann::json;
namespace fs = std::filesystem;

const char* const GREEN = "\033[32m";
const char* const RED = "\033[31m";
const char* const YELLOW = "\033[33m";
const char* const RESET = "\033[0m";

void print_result(const std::string& name, bool success) {
    if (success) std::cout << GREEN << "[PASSED] " << RESET << name << std::endl;
    else std::cout << RED << "[FAILED] " << RESET << name << std::endl;
}

std::string get_cgroup_root() { return "/sys/fs/cgroup"; }

int main() {
    if (geteuid() != 0) {
        std::cerr << RED << "Please run with sudo!" << RESET << std::endl;
        return 1;
    }

    const fs::path ROOT_WORK_DIR = "/tmp/oj_func_test";
    const fs::path CGROUP_OJ_PATH = fs::path(get_cgroup_root()) / "oj";

    std::cout << YELLOW << "\n--- [Functional Handler Integration Test] ---" << RESET << std::endl;

    fs::remove_all(ROOT_WORK_DIR);
    fs::create_directories(ROOT_WORK_DIR);
    oj::FileUtils::create_directory(CGROUP_OJ_PATH.string());

    oj::SandboxRunner sandbox;

    // ==========================================
    // Test 1: Basic Type (Vector Sum)
    // ==========================================
    {
        std::string test_name = "Test 1: Vector Sum (Functional C++)";
        fs::path task_dir = ROOT_WORK_DIR / "task_vec_sum";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_func_01";
        task.language = "cpp";
        task.judge_mode = oj::JudgeMode::Functional;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        task.code = R"(
            class Solution {
            public:
                int sum(vector<int>& nums) {
                    int s = 0;
                    for(int x : nums) s += x;
                    return s;
                }
            };
        )";

        task.function_details_json = R"({
            "function_name": "sum",
            "return_type": "int",
            "params": [ {"name": "nums", "type": "vector<int>"} ]
        })";

        json tcs = {
            {{"input", "[1,2,3]"}, {"output", "6"}},
            {{"input", "[-5, 5]"}, {"output", "0"}}
        };
        task.testcases_json = tcs.dump();

        oj::FunctionalHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        bool passed = (report.overall_status == oj::JudgeStatus::Accepted);
        print_result(test_name, passed);
        if (!passed) std::cout << "  Err: " << report.compile_output.value_or("Runtime Error") << std::endl;
    }

    // ==========================================
    // Test 2: Complex Type (Reverse Linked List)
    // ==========================================
    {
        std::string test_name = "Test 2: Reverse LinkedList (ListNode*)";
        fs::path task_dir = ROOT_WORK_DIR / "task_listnode";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_func_02";
        task.language = "cpp";
        task.judge_mode = oj::JudgeMode::Functional;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        // 用户无需定义 ListNode, 模板已包含
        task.code = R"(
            class Solution {
            public:
                ListNode* reverseList(ListNode* head) {
                    ListNode* prev = nullptr;
                    while(head) {
                        ListNode* next = head->next;
                        head->next = prev;
                        prev = head;
                        head = next;
                    }
                    return prev;
                }
            };
        )";

        task.function_details_json = R"({
            "function_name": "reverseList",
            "return_type": "ListNode*",
            "params": [ {"name": "head", "type": "ListNode*"} ]
        })";

        // input: [1,2,3] -> expect: [3,2,1]
        json tcs = { {{"input", "[1,2,3]"}, {"output", "[3,2,1]"}} };
        task.testcases_json = tcs.dump();

        oj::FunctionalHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::Accepted);
    }

    // ==========================================
    // Test 3: Functional WA
    // ==========================================
    {
        std::string test_name = "Test 3: Functional WA";
        fs::path task_dir = ROOT_WORK_DIR / "task_func_wa";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_func_wa";
        task.language = "cpp";
        task.judge_mode = oj::JudgeMode::Functional;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        task.code = "class Solution { public: int add(int a, int b) { return a - b; } };"; // 错误逻辑
        
        task.function_details_json = R"({
            "function_name": "add", "return_type": "int",
            "params": [{"name":"a","type":"int"}, {"name":"b","type":"int"}]
        })";

        // 输入是两行：a=2, b=3. 代码生成器会处理多参数读取
        // 输入: "2\n3" -> 预期: "5" -> 实际: "-1"
        json tcs = { {{"input", "2\n3"}, {"output", "5"}} };
        task.testcases_json = tcs.dump();

        oj::FunctionalHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::WrongAnswer);
    }

    

    std::cout << YELLOW << "\n--- Cleanup ---" << RESET << std::endl;
    fs::remove_all(ROOT_WORK_DIR);

    return 0;
}