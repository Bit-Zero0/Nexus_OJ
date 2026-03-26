#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>     // for access()
#include <sys/stat.h>   // for rmdir()

// 包含我们正在测试的所有模块
#include "../src/common/types.h"
#include "../src/utils/file_utils.h"
#include "../src/execution/compiler.h"
#include "../src/execution/sandbox_runner.h"

// --- 别名和常量 ---
namespace fs = std::filesystem;
const char* const GREEN = "\033[32m";
const char* const RED = "\033[31m";
const char* const YELLOW = "\033[33m";
const char* const RESET = "\033[0m";
// ---

/**
 * @brief 运行一个测试场景并打印结果
 */
void run_test_case(const std::string& name, bool success) {
    if (success) {
        std::cout << GREEN << "[PASSED] " << RESET << name << std::endl;
    } else {
        std::cout << RED << "[FAILED] " << RESET << name << std::endl;
    }
}




int main() {
    // --- 1. 设置 ---
    const fs::path WORK_DIR = "../tmp/oj_integration_test";
    
    std::cout << YELLOW << "--- Setup ---" << RESET << std::endl;
    std::cout << "Creating temporary work directory: " << WORK_DIR.string() << std::endl;
    
    // (在测试开始前, 强制清理一次旧的)
    fs::remove_all(WORK_DIR); 

    // 调用我们新的 oj::SandboxRunner::setup_workdir
    if (!oj::SandboxRunner::setup_workdir(WORK_DIR)) {
        std::cerr << RED << "FATAL: Could not setup workdir. Check permissions." << RESET << std::endl;
        return 1;
    }
    
    oj::Compiler compiler;
    oj::SandboxRunner runner; // (假设构造函数是默认的)
    bool all_passed = true;

    // --- 2. 运行测试 ---
    std::cout << YELLOW << "\n--- Running Tests ---" << RESET << std::endl;

    // 测试 1: 成功编译并运行 (C++ stdio)
    {
        const std::string test_name = "Test 1: Successful Compile & Run (C++)";
        
        // 1. 准备 Task
        oj::JudgeTask task_success;
        task_success.submission_id = "sub-success-01"; // 这将是二进制文件名
        task_success.language = "cpp";
        // (一个简单的 C++ stdin -> stdout 程序)
        task_success.code = R"(
            #include <iostream>
            #include <string>
            int main() { 
                std::string name;
                int age;
                std::cin >> name >> age;
                std::cout << "Hello " << name << "! You are " << age << "."; 
                return 0;
            }
        )";
        // (设置一个合理的 Rlimit)
        task_success.rlimit = {262144, 1000, 1000, 16384, 10};

        // 2. 编译
        oj::CompileResult compile_result = compiler.compile(task_success, WORK_DIR);

        bool compile_ok = compile_result.success;
        if (!compile_ok) {
            run_test_case(test_name, false);
            std::cout << "  - [Sub-Step Failed] Compilation failed: " << compile_result.error_message << std::endl;
            all_passed = false;
        } else {
            // 3. 准备输入
            std::string test_input = "World 123";
            oj::FileUtils::prepare_test_case_input(WORK_DIR, test_input);

            // 4. 运行
            // (二进制文件在 chroot 根目录下的路径, 基于你的 compile 实现)
            std::string chroot_binary_path = "/" + task_success.submission_id+".exe"; 
            
            oj::SingleTestResult run_result = runner.run(
                WORK_DIR.string(),
                chroot_binary_path,
                task_success.rlimit
            );

            // 5. 断言
            std::string expected_stdout = "Hello World! You are 123.";
            bool check1 = (run_result.exit_code == 0);
            bool check2 = (run_result.stdout_output == expected_stdout);
            bool check3 = (run_result.stderr_output.empty());

            bool passed = check1 && check2 && check3;
            run_test_case(test_name, passed);
            if (!passed) {
                std::cout << "  - Expected exit_code: 0, Got: " << run_result.exit_code << std::endl;
                std::cout << "  - Expected stdout: '" << expected_stdout << "'" << std::endl;
                std::cout << "  -      Got stdout: '" << run_result.stdout_output << "'" << std::endl;
                std::cout << "  - Expected stderr empty, Got: '" << run_result.stderr_output << "'" << std::endl;
                all_passed = false;
            }
        }
    }

    // 测试 2: 编译失败 (Compiler 模块)
    {
        const std::string test_name = "Test 2: Compile Error (Stops before Sandbox)";
        
        oj::JudgeTask task_fail;
        task_fail.submission_id = "sub-fail-02";
        task_fail.language = "cpp";
        task_fail.code = "int main() { std::cot << 1; }"; // 语法错误
        task_fail.rlimit = {262144, 1000, 1000, 16384, 10};

        // 1. 编译
        oj::CompileResult compile_result = compiler.compile(task_fail, WORK_DIR);
        
        // 2. 断言
        bool check1 = !compile_result.success;
        bool check2 = !compile_result.error_message.empty();
        
        bool passed = check1 && check2;
        run_test_case(test_name, passed);
        if (!passed) {
            std::cout << "  - Expected compile_result.success=false, Got: true" << std::endl;
            std::cout << "  - Expected compile error message, Got: (empty)" << std::endl;
            all_passed = false;
        }
    }

    // 测试 3: 运行时错误 (Sandbox 模块)
    {
        const std::string test_name = "Test 3: Runtime Error (Segfault)";
        
        oj::JudgeTask task_re;
        task_re.submission_id = "sub-re-03";
        task_re.language = "cpp";
        task_re.code = "int main() { int* p = nullptr; *p = 10; return 0; }"; // 段错误
        task_re.rlimit = {262144, 1000, 1000, 16384, 10};

        // 1. 编译
        oj::CompileResult compile_result = compiler.compile(task_re, WORK_DIR);
        if (!compile_result.success) {
            run_test_case(test_name, false);
            std::cout << "  - [Sub-Step Failed] Compilation failed unexpectedly." << std::endl;
            all_passed = false;
        } else {
            // 2. 准备输入 (空)
            oj::FileUtils::prepare_test_case_input(WORK_DIR, "");
            
            // 3. 运行
            std::string chroot_binary_path = "/" + task_re.submission_id+ ".exe";
            oj::SingleTestResult run_result = runner.run(
                WORK_DIR.string(),
                chroot_binary_path,
                task_re.rlimit
            );
            
            // 4. 断言 (我们期望非 0 退出)
            // (我们的 sandbox_runner.cpp 在 WIFEXITED(status) 为 false 时返回 -1)
            bool check1 = (run_result.exit_code == -1); 
            bool check2 = (run_result.stdout_output.empty());
            
            bool passed = check1 && check2;
            run_test_case(test_name, passed);
            if (!passed) {
                std::cout << "  - Expected exit_code=-1 (Signal), Got: " << run_result.exit_code << std::endl;
                std::cout << "  - (Note: stderr may contain OS message: '" << run_result.stderr_output << "')" << std::endl;
                all_passed = false;
            }
        }
    }

    // --- 3. 清理 ---
    std::cout << YELLOW << "\n--- Cleanup ---" << RESET << std::endl;
    try {
        // (使用 fs::remove_all 来递归删除 work_dir 及其所有子目录)
        //fs::remove_all(WORK_DIR);
        std::cout << "Removed work directory: " << WORK_DIR.string() << std::endl;
    } catch (const fs::filesystem_error& e) {
        std::cerr << "Cleanup failed: " << e.what() << std::endl;
        std::cerr << "WARNING: You may need to manually remove mounts or directories." << std::endl;
    }
    
    // --- 4. 最终总结 ---
    std::cout << YELLOW << "\n--- Summary ---" << RESET << std::endl;
    if (all_passed) {
        std::cout << GREEN << "All integration tests passed!" << RESET << std::endl;
        return 0;
    } else {
        std::cout << RED << "One or more integration tests FAILED." << RESET << std::endl;
        return 1;
    }
}