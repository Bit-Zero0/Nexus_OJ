#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <unistd.h>
#include <sys/stat.h>
#include <thread>

// 包含我们正在测试的所有模块
#include "../src/common/types.h"
#include "../src/utils/file_utils.h"
#include "../src/execution/compiler.h"
#include "../src/execution/sandbox_runner.h"



// (假设 RlimitApplier.h 和 CgroupConfig.h 已被 sandbox_runner.h 间接包含或使用)
// (我们不需要在这里 #include 它们, 因为我们只调用 sandbox_runner)

// --- 别名和常量 ---
namespace fs = std::filesystem;
namespace fs = std::filesystem;
const char* const GREEN = "\033[32m";
const char* const RED = "\033[31m";
const char* const YELLOW = "\033[33m";
const char* const RESET = "\033[0m";


void run_test_case(const std::string& name, bool success) {
    if (success) {
        std::cout << GREEN << "[PASSED] " << RESET << name << std::endl;
    } else {
        std::cout << RED << "[FAILED] " << RESET << name << std::endl;
    }
}


std::string get_cgroup_root() {
    //return "/sys/fs/cgroup"; // (简化版: 假设在根 cgroup)
    // (container.cpp 的 user.slice 路径更健壮, 但也更复杂)
     return "/sys/fs/cgroup/user.slice/user-" + std::to_string(getuid()) + ".slice" +"/oj";
}

int main() {

    std::thread consumer_thread([]() {
    // --- 1. 设置 ---
    const fs::path WORK_DIR = "../tmp/oj_full_test";
    
    // 【重要】
    // CgroupConfig 需要在 /sys/fs/cgroup 下创建子目录
    // 1. 确保你的 Cgroup v2 路径正确
    // 2. 确保你有 *写* 权限
    // 3. *如果* CgroupConfig 创建失败, 你会看到 "InternalError"
    const fs::path CGROUP_OJ_PATH = fs::path(get_cgroup_root()) / "test01";
    
    std::cout << YELLOW << "--- Setup ---" << RESET << std::endl;
    std::cout << "Work Dir: " << WORK_DIR.string() << std::endl;
    std::cout << "Cgroup Dir: " << CGROUP_OJ_PATH.string() << std::endl;

    fs::remove_all(WORK_DIR); 
    
    // (设置 workdir)
    if (!oj::SandboxRunner::setup_workdir(WORK_DIR)) {
        std::cerr << RED << "FATAL: Could not setup workdir." << RESET << std::endl;
        return 1;
    }
    
    // (设置 Cgroup 根目录)
    if (!oj::FileUtils::create_directory(CGROUP_OJ_PATH.string())) {
         if (errno != EEXIST) {
            std::cerr << RED << "FATAL: Could not create Cgroup root dir. " << RESET
                      << "Check permissions or path: " << CGROUP_OJ_PATH << std::endl;
            perror("mkdir cgroup");
            return 1;
        }
    }

    oj::Compiler compiler;
    oj::SandboxRunner runner;
    bool all_passed = true;

    // --- 2. 运行测试 ---
    std::cout << YELLOW << "\n--- Running Tests ---" << RESET << std::endl;

    // 测试 1: 成功编译并运行 (A+B)
    {
        const std::string test_name = "Test 1: Successful Compile & Run (A+B)";
        
        oj::JudgeTask task_success;
        // (我们使用 work_dir 的 *文件名* 作为 Cgroup 名称)
        // (所以我们必须确保 work_dir 路径是 /tmp/oj_full_test/sub-success-01)
        std::string sub_id = "sub-success-01";
        task_success.submission_id = sub_id;
        fs::path job_work_dir = WORK_DIR;
        fs::path job_cgroup_root = CGROUP_OJ_PATH; // (我们更新了 CgroupConfig, 它会处理 /oj/sub-id)

        // (重新设置 workdir, 包含 sub_id)
        oj::SandboxRunner::setup_workdir(job_work_dir); 
        
        task_success.language = "cpp";
        task_success.code = R"(
            #include <iostream>
            int main() { int a, b; std::cin >> a >> b; std::cout << (a+b); return 0; }
        )";
        
        // (设置一个严格的 Rlimit 和 Cgroup)
        // mem=128MB, cpu=1000ms (1s), stack=16MB, procs=10
        task_success.rlimit = {131072, 1000, 1000, 16384, 10};

        // 1. 编译
        oj::CompileResult compile_result = compiler.compile(task_success, job_work_dir.string());

        if (!compile_result.success) {
            run_test_case(test_name, false);
        } else {
            // 2. 准备输入
            oj::FileUtils::prepare_test_case_input(job_work_dir, "10 20");
            
            // 3. 运行
            // (chroot 路径现在是 /)
            // (binary_path 是 /user_binary, 假设 compiler 总是这样命名)
            std::string chroot_binary_path = "/" + oj::FileUtils::add_suffix(sub_id , "exe"); 
            std::cout <<"binary_path : "  << chroot_binary_path << std::endl;
            std::cout <<"job_work_dir : "  << job_work_dir << std::endl;

            
            oj::SingleTestResult run_result = runner.run(
                job_work_dir.string(),
                chroot_binary_path,
                task_success.rlimit
            );

            // 4. 断言
            std::string expected_stdout = "30";
            bool check1 = (run_result.exit_code == 0);
            bool check2 = (run_result.stdout_output == expected_stdout);
            
            bool passed = check1 && check2;
            run_test_case(test_name, passed);
            if (passed) {
                 std::cout << "  - Exit Code: " << run_result.exit_code << std::endl;
                 std::cout << "  - Stdout: '" << run_result.stdout_output << "'" << std::endl;
                 std::cout << "  - Stderr: '" << run_result.stderr_output << "'" << std::endl;
                 all_passed = false;
            }
        }
    }
    
    // (您可以添加更多测试, 如 TLE / MLE / RE)

    // --- 3. 清理 ---
    // (清理 work_dir, Cgroup 目录通常需要 root 手动清理)
        //fs::remove_all(WORK_DIR);

        return 111;
    });

    consumer_thread.join();

    
    return 0;
}