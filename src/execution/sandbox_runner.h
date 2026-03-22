#pragma once

#include "../common/types.h" // 包含 SingleTestResult, RlimitConfig
#include "../utils/file_utils.h"
#include "cgroup_config.h"
#include "rlimit_applier.h"
#include "seccomp_rules.h"


#include <iostream>       // for perror
#include <stdexcept>      // for std::runtime_error
#include <vector>
#include <thread>         // for std::thread
#include <chrono>         // for steady_clock
#include <fstream>

// --- Unix Headers ---
#include <unistd.h>     // for pipe, fork, execv, dup2, close, _exit
#include <sys/wait.h>   // for waitpid
#include <sys/time.h>   // for rusage
#include <sys/resource.h> // for rusage
#include <sys/resource.h> // for setrlimit, rusage
#include <fcntl.h>
#include <sys/stat.h>
#include <seccomp.h>    // for seccomp
#include <cerrno>
#include <cstring>
#include <sys/mount.h>

namespace fs = std::filesystem;


namespace oj {

/**
 * @brief 封装了 nsjail 沙盒的调用
 *
 * 负责处理所有 C++ 进程通信 (fork, pipe, exec, wait)
 * 并正确设置 nsjail 的资源限制参数。
 */


class SandboxRunner {
public:
    /**
     * @param nsjail_path nsjail 可执行文件的路径
     */
    SandboxRunner(std::string nsjail_path = "/usr/bin/nsjail");

    //SandboxRunner();


    /**
     * @brief 运行沙盒并返回原始结果
     *
     * @param work_dir 进程的工作目录 (chroot 的根)
     * @param binary_path 要在沙盒中执行的程序路径 (e.g., /tmp/run-123/user_binary)
     * @param rlimit 资源限制
     * @return SingleTestResult 包含 stdout, stderr, 退出码和资源使用情况
     */
    SingleTestResult run(
        const fs::path& work_dir,
        const fs::path& binary_path_in_chroot,
        const RlimitConfig& rlimit,
        const std::vector<std::string>& args = {},
        const std::string& language = "cpp"
    );

    //static bool prepare_sandbox_workdir(fs::path sandbox_dir , std::string code_language);
    
    bool setup_workdir(const fs::path& work_dir);

    static bool prepare_test_case_input(const fs::path& work_dir, const std::string& test_input);


private:
    std::string nsjail_path_;

//     /**
//      * @brief (辅助) 构建 nsjail 的 C 风格 argv 列表
//      * @param arg_strings 用于保持 std::string 的生命周期
//      * @param argv 最终传递给 execv 的 char* 数组
//      */
//     void build_nsjail_args(
//         const std::string& work_dir,
//         const std::string& binary_path,
//         const RlimitConfig& rlimit,
//         std::vector<std::string>& arg_strings,
//         std::vector<char*>& argv
//     );
};

} // namespace oj