#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>

// 引入核心模块
#include "../src/common/types.h"
#include "../src/utils/file_utils.h"
#include "../src/execution/sandbox_runner.h"
#include "../src/core/acm_handler.h"
#include "../src/utils/json.hpp"

using json = nlohmann::json;
namespace fs = std::filesystem;

// --- 颜色常量 ---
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
    // 0. 权限检查
    if (geteuid() != 0) {
        std::cerr << RED << "Please run with sudo!" << RESET << std::endl;
        return 1;
    }

    const fs::path ROOT_WORK_DIR = "../tmp/oj_acm_test";
    const fs::path CGROUP_OJ_PATH = fs::path(get_cgroup_root()) / "oj";

    std::cout << YELLOW << "\n--- [ACM Handler Full Integration Test] ---" << RESET << std::endl;
    
    // 1. 环境清理与初始化
    fs::remove_all(ROOT_WORK_DIR);
    fs::create_directories(ROOT_WORK_DIR);
    
    // 确保 Cgroup 目录存在
    if (!oj::FileUtils::create_directory(CGROUP_OJ_PATH.string())) {
        if (errno != EEXIST) {
            std::cerr << RED << "FATAL: Cannot create cgroup dir." << RESET << std::endl;
            return 1;
        }
    }

    // 实例化 SandboxRunner (用于 setup_workdir)
    oj::SandboxRunner sandbox; 

    // ==========================================
    // Test 1: C++ Normal AC (A + B)
    // ==========================================
    {
        std::string test_name = "Test 1: C++ Normal AC (A+B)";
        fs::path task_dir = ROOT_WORK_DIR / "task_ac";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_ac";
        task.language = "cpp";
        task.judge_mode = oj::JudgeMode::ACM;
        task.judge_method = oj::JudgeMethod::Normal; // 显式指定普通模式
        task.judge_config.ignore_whitespace = true;
        
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10}; 

        task.code = R"(
            #include <iostream>
            int main() { int a, b; std::cin >> a >> b; std::cout << (a + b); return 0; }
        )";

        json tcs = { {{"input", "1 2"}, {"output", "3"}}, {{"input", "10 20"}, {"output", "30"}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        bool passed = (report.overall_status == oj::JudgeStatus::Accepted);
        print_result(test_name, passed);
        if(!passed) std::cout << "  Got Status: " << (int)report.overall_status << " Msg: " << report.compile_output.value_or("") << std::endl;
    }

    // ==========================================
    // Test 2: C++ Normal WA
    // ==========================================
    {
        std::string test_name = "Test 2: C++ Normal WA";
        fs::path task_dir = ROOT_WORK_DIR / "task_wa";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_wa";
        task.language = "cpp";
        task.judge_method = oj::JudgeMethod::Normal;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        task.code = R"(
            #include <iostream>
            int main() { int a, b; std::cin >> a >> b; std::cout << (a - b); return 0; }
        )";

        json tcs = { {{"input", "10 2"}, {"output", "12"}} }; // 10-2=8 != 12
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::WrongAnswer);
    }

    // ==========================================
    // Test 3: C++ TLE
    // ==========================================
    {
        std::string test_name = "Test 3: C++ TLE (Infinite Loop)";
        fs::path task_dir = ROOT_WORK_DIR / "task_tle";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_tle";
        task.language = "cpp";
        task.judge_method = oj::JudgeMethod::Normal;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        task.code = R"(
            int main() { 
                volatile int i = 0; 
                while(true) i++; 
                return 0; 
            }
        )";

        json tcs = { {{"input", "1"}, {"output", "1"}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::TimeLimitExceeded);
    }

    // ==========================================
    // Test 4: C++ RE (Runtime Error)
    // ==========================================
    {
        std::string test_name = "Test 4: C++ RE (Div by Zero)";
        fs::path task_dir = ROOT_WORK_DIR / "task_re";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_re";
        task.language = "cpp";
        task.judge_method = oj::JudgeMethod::Normal;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        task.code = R"(
            #include <iostream>
            int main() { 
                int a = 10; volatile int b = 0; 
                std::cout << (a / b); 
                return 0; 
            }
        )";

        json tcs = { {{"input", ""}, {"output", ""}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::RuntimeError);
    }

    // ==========================================
    // Test 5: C++ MLE (Memory Limit)
    // ==========================================
    {
        std::string test_name = "Test 5: C++ MLE";
        fs::path task_dir = ROOT_WORK_DIR / "task_mle";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_mle";
        task.language = "cpp";
        task.judge_method = oj::JudgeMethod::Normal;
        // 限制 10MB
        task.rlimit = {10, 1000, 1000, 16384, 256, 10};

        task.code = R"(
            #include <vector>
            #include <cstring>
            int main() {
                // 尝试分配 50MB 并写入
                std::vector<char> v(50 * 1024 * 1024);
                memset(v.data(), 1, v.size());
                return 0;
            }
        )";

        json tcs = { {{"input", ""}, {"output", ""}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        bool passed = (report.overall_status == oj::JudgeStatus::MemoryLimitExceeded || 
                       report.overall_status == oj::JudgeStatus::RuntimeError);
        print_result(test_name, passed);
    }

    // ==========================================
    // Test 6: Validator (Float Comparison)
    // ==========================================
    {
        std::string test_name = "Test 6: Validator (Float 1e-6)";
        fs::path task_dir = ROOT_WORK_DIR / "task_float";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_float";
        task.language = "cpp";
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        // 【关键】显式指定普通模式，避免随机未初始化进入 SPJ 模式
        task.judge_method = oj::JudgeMethod::Normal;

        // 启用 Float Validator 配置
        task.judge_config.is_token_mode = true;
        task.judge_config.is_float = true;
        task.judge_config.float_epsilon = 1e-6;

        // 输出 3.1415926, 答案 3.1415929, 差值 3e-7 < 1e-6
        task.code = R"(#include <iostream> 
                       int main() { std::cout << "3.1415926"; return 0; })";

        json tcs = { {{"input", ""}, {"output", "3.1415929"}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::Accepted);
        if(report.overall_status != oj::JudgeStatus::Accepted) {
            std::cout << "  Got: " << (int)report.overall_status << std::endl;
        }
    }

    // ==========================================
    // Test 7: Python SPJ AC
    // ==========================================
    {
        std::string test_name = "Test 7: SPJ AC (Python)";
        fs::path task_dir = ROOT_WORK_DIR / "task_spj_py";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_spj_py";
        task.language = "cpp";
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        // 开启 SPJ 并指定语言为 Python
        task.judge_method = oj::JudgeMethod::SPJ;
        task.spj_language = "python";

        // Python SPJ 代码
        task.spj_source_code = R"(
import sys
try:
    with open(sys.argv[2], 'r') as f:
        content = f.read()
    if "OK" in content:
        sys.exit(0)
    else:
        sys.exit(1)
except Exception:
    sys.exit(1)
)";

        task.code = R"(#include <iostream> 
                       int main() { std::cout << "OK"; return 0; })";

        json tcs = { {{"input", ""}, {"output", ""}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        print_result(test_name, report.overall_status == oj::JudgeStatus::Accepted);
    }

    // ==========================================
    // Test 8: Python Submission AC
    // ==========================================
    {
        std::string test_name = "Test 8: Python Submission AC (A+B)";
        fs::path task_dir = ROOT_WORK_DIR / "task_py_ac";
        sandbox.setup_workdir(task_dir.string());

        oj::JudgeTask task;
        task.submission_id = "sub_py_ac";
        task.language = "python"; // 提交 Python 代码
        task.judge_method = oj::JudgeMethod::Normal;
        task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

        // Python A+B 代码
        task.code = "import sys\nfor line in sys.stdin:\n    a, b = map(int, line.split())\n    print(a + b)";

        json tcs = { {{"input", "1 2"}, {"output", "3"}} };
        task.testcases_json = tcs.dump();

        oj::AcmHandler handler(task, task_dir);
        oj::JudgeReport report = handler.run();

        bool passed = (report.overall_status == oj::JudgeStatus::Accepted);
        print_result(test_name, passed);
        if(!passed) {
             std::cout << "  Got: " << (int)report.overall_status 
                       << " Msg: " << report.compile_output.value_or("") << std::endl;
        }
    }

    std::cout << YELLOW << "\n--- Cleanup ---" << RESET << std::endl;
    //fs::remove_all(ROOT_WORK_DIR);

    return 0;
}