#include <iostream>
#include <string>
#include <vector>
#include <filesystem>   // 【新增】 C++17 filesystem 库
#include <unistd.h>     // for access(), unlink()
#include <sys/stat.h>   // for rmdir()

// 包含我们正在测试的模块
#include "../src/execution/compiler.h"
#include "../src/utils/file_utils.h"
#include "../src/common/types.h" // 【新增】 包含 JudgeTask 定义

// (这是一个独立的测试, 我们不链接 logger, 仅使用 std::cout)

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

/**
 * @brief 清理测试目录和文件
 * (已更新: 现在根据 submission_id 清理二进制文件)
 */
void cleanup(const fs::path& work_dir, const std::vector<std::string>& submission_ids) {
    std::cout << YELLOW << "\n--- Cleanup ---" << RESET << std::endl;

    // 清理源代码
    unlink((work_dir / "main.cpp").c_str());
    unlink((work_dir / "main.rs").c_str());
    unlink((work_dir / "main.c").c_str());
    
    // 根据 submission_id 清理二进制文件
    for (const auto& sub_id : submission_ids) {
        // 你的 compile 方法使用 get_binary_filename(submission_id)
        // 我们假设它返回的就是 submission_id
        unlink((work_dir / sub_id).c_str());
    }

    // 删除目录
    if (rmdir(work_dir.c_str()) == 0) {
        std::cout << "Removed directory: " << work_dir.string() << std::endl;
    } else {
        std::cout << "Could not remove directory: " << work_dir.string() << std::endl;
    }
}


int main() {
    // --- 1. 设置 ---
    const fs::path WORK_DIR = "../tmp/oj_compiler_test";
    
    std::cout << YELLOW << "--- Setup ---" << RESET << std::endl;
    std::cout << "Creating temporary work directory: " << WORK_DIR.string() << std::endl;
    // (假设 FileUtils::createDirectory 接受 std::string)
    if (!oj::FileUtils::create_directory(WORK_DIR.string())) {
        if (errno == EEXIST) {
             std::cout << "Directory already exists. Continuing." << std::endl;
        } else {
            std::cerr << RED << "FATAL: Could not create /tmp/ directory. Check permissions." << RESET << std::endl;
            perror("mkdir failed");
            return 1;
        }
    }
    
    oj::Compiler compiler;
    bool all_passed = true;
    std::vector<std::string> submission_ids_to_clean; // 用于清理

    // --- 2. 运行测试 ---
    std::cout << YELLOW << "\n--- Running Tests ---" << RESET << std::endl;

    // 测试 1: 成功编译 (C++)
    {
        const std::string test_name = "Test 1: Successful C++ Compilation";
        
        // 【已更新】 创建一个 mock JudgeTask
        oj::JudgeTask task_success;
        task_success.submission_id = "sub-test-success-01";
        task_success.language = "cpp";
        task_success.code = R"(
            #include <iostream>
            int main() { std::cout << "Hello Compiler!"; return 0; }
        )";
        submission_ids_to_clean.push_back(task_success.submission_id);

        // 【已更新】 调用新的 compile 接口
        oj::CompileResult result = compiler.compile(task_success, WORK_DIR);
        
        // 检查点
        bool check1 = result.success;
        bool check2 = result.error_message.empty();
        bool check3 = (access(result.binary_path.c_str(), F_OK) == 0); 
        
        bool passed = check1 && check2 && check3;
        run_test_case(test_name, passed);
        if (!passed) {
            std::cout << "  - Expected result.success=true, got " << result.success << std::endl;
            std::cout << "  - Expected error_message empty, got: " << result.error_message << std::endl;
            std::cout << "  - Expected binary file '" << result.binary_path << "' to exist." << std::endl;
            all_passed = false;
        }
    }

    // 测试 2: 编译失败 (C++ 语法错误)
    {
        const std::string test_name = "Test 2: Failed C++ Compilation (Syntax Error)";
        
        // 【已更新】 创建一个 mock JudgeTask
        oj::JudgeTask task_fail;
        task_fail.submission_id = "sub-test-fail-02";
        task_fail.language = "cpp";
        task_fail.code = R"(
            #include <iostream>
            int main() { std::cot << "Syntax Error"; return 0; }
        )";
        submission_ids_to_clean.push_back(task_fail.submission_id);

        oj::CompileResult result = compiler.compile(task_fail, WORK_DIR);

        // 检查点
        bool check1 = !result.success;
        bool check2 = !result.error_message.empty();
        bool check3 = (result.error_message.find("error:") != std::string::npos);

        bool passed = check1 && check2 && check3;
        run_test_case(test_name, passed);
        if (!passed) {
            std::cout << "  - Expected result.success=false, got " << result.success << std::endl;
            std::cout << "  - Expected error_message to contain 'error:', got: " << result.error_message << std::endl;
            all_passed = false;
        }
    }

    // 测试 3: 不支持的语言
    {
        const std::string test_name = "Test 3: Unsupported Language (Python)";
        
        // 【已更新】 创建一个 mock JudgeTask
        oj::JudgeTask task_lang;
        task_lang.submission_id = "sub-test-lang-03";
        task_lang.language = "python";
        task_lang.code = "print('Hello')";
        submission_ids_to_clean.push_back(task_lang.submission_id);
        
        oj::CompileResult result = compiler.compile(task_lang, WORK_DIR);
        
        // 检查点
        bool check1 = !result.success;
        bool check2 = (result.error_message.find("Unsupported language") != std::string::npos);

        bool passed = check1 && check2;
        run_test_case(test_name, passed);
        if (!passed) {
            std::cout << "  - Expected result.success=false, got " << result.success << std::endl;
            std::cout << "  - Expected error 'Unsupported language', got: " << result.error_message << std::endl;
            all_passed = false;
        }
    }

    // 测试 4: 写入文件失败 (目录不存在)
    {
        const std::string test_name = "Test 4: Filesystem Error (Write Failure)";
        const fs::path BAD_WORK_DIR = "/tmp/oj-test-nonexistent-dir-99";
        
        rmdir(BAD_WORK_DIR.c_str()); 

        // 【已更新】 创建一个 mock JudgeTask
        oj::JudgeTask task_fs;
        task_fs.submission_id = "sub-test-fs-04";
        task_fs.language = "cpp";
        task_fs.code = "int main(){}";
        
        oj::CompileResult result = compiler.compile(task_fs, BAD_WORK_DIR);
        
        // 检查点 (你的新代码会在 get_source_filename 之前失败)
        // 你的新代码会在 writeFile 失败, 这很好
        bool check1 = !result.success;
        bool check2 = (result.error_message.find("Failed to write source code") != std::string::npos);

        bool passed = check1 && check2;
        run_test_case(test_name, passed);
        if (!passed) {
            std::cout << "  - Expected result.success=false, got " << result.success << std::endl;
            std::cout << "  - Expected error 'Failed to write', got: " << result.error_message << std::endl;
            all_passed = false;
        }
    }

    // --- 3. 清理 ---
    //cleanup(WORK_DIR, submission_ids_to_clean);
    
    // --- 4. 最终总结 ---
    std::cout << YELLOW << "\n--- Summary ---" << RESET << std::endl;
    if (all_passed) {
        std::cout << GREEN << "All compiler tests passed!" << RESET << std::endl;
        return 0;
    } else {
        std::cout << RED << "One or more compiler tests FAILED." << RESET << std::endl;
        return 1;
    }
}