#include "sandbox_runner.h"



namespace oj {

#define STACK_SIZE (1024 * 1024) // 1MB 栈
const uid_t CONTAINER_UID = 65534; // nobody
const gid_t CONTAINER_GID = 65534; // nogroup

// /**
//  * @brief 用于在 clone 时传递给子进程的参数
//  */
// struct ChildParams {
//     int stdin_pipe[2];
//     int stdout_pipe[2];
//     int stderr_pipe[2];
    
//     std::string rootfs_path;
//     std::string program_path; // chroot 内的程序路径
//     RlimitConfig rlimit;
//     std::vector<std::string> args;
//     std::string language;
//     int sync_pipe_fd; // 用于等待父进程信号
//     int error_pipe_fd;
// };


// // (UID/GID 映射辅助函数, 来自你的 container.cpp)
// static bool write_mapping(pid_t pid, const std::string& path, const std::string& mapping) {
//     int fd = open(path.c_str(), O_WRONLY);
//     if (fd == -1) {
//         std::cerr << "[Parent] Failed to open " << path << ": " << strerror(errno) << std::endl;
//         return false;
//     }
//     if (write(fd, mapping.c_str(), mapping.size()) == -1) {
//         std::cerr << "[Parent] Failed to write to " << path << ": " << strerror(errno) << std::endl;
//         close(fd);
//         return false;
//     }
//     close(fd);
//     return true;
// }

// // (Seccomp 辅助函数, 来自你的 container.cpp)
// static void apply_seccomp(const std::string& language) {
//     scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ERRNO(EPERM));
//     if (!ctx) {
//         perror("[Child] seccomp_init failed"); _exit(110);
//     }

//     // 【核心改动】：使用 SeccompRules 获取列表
//     std::vector<int> syscalls = SeccompRules::get_allowed_syscalls(language);

//     for (int syscall : syscalls) {
//         // SCMP_ACT_ALLOW: 允许执行
//         if (seccomp_rule_add(ctx, SCMP_ACT_ALLOW, syscall, 0) < 0) {
//             // 注意：某些 syscall 可能在旧内核上不存在，可以忽略错误或打印警告
//             // std::cerr << "Warning: Failed to add syscall " << syscall << std::endl;
//         }
//     }

//     if (seccomp_load(ctx) < 0) {
//         perror("[Child] seccomp_load failed"); _exit(112);
//     }
//     seccomp_release(ctx);
// }



/**
 * @brief (辅助) 将字符串数据写入管道
 */
// static void write_to_pipe(int fd, const std::string& in_buffer) {
//     write(fd, in_buffer.c_str(), in_buffer.length());
//     close(fd); // 写入完毕, 关闭管道, 子进程会收到 EOF
// }


// (挂载辅助函数, 来自你的 container.cpp)
// static void perform_mounts(const std::string& rootfs) {
//     // 基础系统库的最小化只读挂载
//     std::vector<std::pair<std::string, std::string>> mounts = {
//         {"/lib", rootfs + "/lib"},
//         {"/lib64", rootfs + "/lib64"},
//         // {"/usr/lib", rootfs + "/usr/lib"},
//         {"/usr", rootfs + "/usr"},
//         {"/bin", rootfs + "/bin"},
//         // {"/usr/bin", rootfs + "/usr/bin"},
//         {"/etc" , rootfs + "/etc"}
//         // 注意: /etc (如 /etc/ld.so.cache) 也可能需要
//     };

//     for (const auto& m : mounts) {
//         const std::string& src = m.first;
//         const std::string& dst = m.second;
//         // 确保挂载点目录存在
//         // (注意: 我们假设 FileUtils::createDirectory 已经由 Compiler 创建了 work_dir)
//         // (这里我们只是在 chroot 内部创建挂载点目录)
//         if (mkdir(dst.c_str(), 0755) == -1 && errno != EEXIST) {
//              std::cerr << "[Child] Failed to create dir " << dst << ": " << strerror(errno) << std::endl;
//              continue;
//         }
//         if (mount(src.c_str(), dst.c_str(), nullptr, MS_BIND | MS_RDONLY | MS_REC, nullptr) == -1) {
//             std::cerr << "[Child] Bind mount failed for " << src << ": " << strerror(errno) << std::endl;
//             // (非致命错误, 继续)
//         }
//     }
    
//     // (挂载 /proc, 你的代码中注释掉了, 但它对某些程序是必需的)
//     std::string proc_path = rootfs + "/proc";
//     mkdir(proc_path.c_str(), 0755);
//     if (mount("proc", proc_path.c_str(), "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr) == -1) {
//          std::cerr << "[Child] Mount /proc failed: " << strerror(errno) << std::endl;
//     }
// }


bool SandboxRunner::prepare_test_case_input(const fs::path& work_dir, const std::string& test_input) {
    fs::path input_file = work_dir / "input.txt";

    // (FileUtils::writeFile 已经存在, 直接用它)
    return oj::FileUtils::write_file(input_file.string(), test_input);
}



SandboxRunner::SandboxRunner(std::string nsjail_path)
    :nsjail_path_(nsjail_path)
{}


SingleTestResult SandboxRunner::run(
        const fs::path& work_dir,
        const fs::path& binary_path_in_chroot,
        const RlimitConfig& rlimit,
        const std::vector<std::string>& args,
        const std::string& language
    )
{
    SingleTestResult result{};
    auto start_time = std::chrono::steady_clock::now();

    pid_t pid = fork();

    if (pid == -1) {
        result.status = JudgeStatus::InternalError;
        result.stderr_output = "fork failed";
        return result;
    }

    if (pid == 0) {
        // ================= 子进程 =================

        // 1. I/O 重定向
        // 我们在这里把 input.txt / output.txt 绑定到 stdin / stdout
        // 当 nsjail 启动时，它会继承这些文件描述符
        
        fs::path input_path = work_dir / "input.txt";
        fs::path output_path = work_dir / "output.txt";
        fs::path err_path = work_dir / "err.txt";

        int in_fd = open(input_path.c_str(), O_RDONLY);
        int out_fd = open(output_path.c_str(), O_WRONLY | O_TRUNC); // 文件已由 setup_workdir 创建
        int err_fd = open(err_path.c_str(), O_WRONLY | O_TRUNC);

        if (in_fd == -1 || out_fd == -1 || err_fd == -1) {
            perror("Child: Failed to open I/O files");
            _exit(1);
        }

        dup2(in_fd, STDIN_FILENO);
        dup2(out_fd, STDOUT_FILENO);
        dup2(err_fd, STDERR_FILENO);

        close(in_fd); close(out_fd); close(err_fd);

        // 2. 构建 nsjail 参数
        std::vector<std::string> arg_strs;
        std::vector<char*> argv;

        // --- 基础配置 ---
        // arg_strs.push_back("sudo");
        arg_strs.push_back(nsjail_path_);

        arg_strs.push_back("-Mo"); // Mode: ONCE (运行一次即退出)
        arg_strs.push_back("-v");
        
        // --- Chroot 配置 ---
        arg_strs.push_back("--chroot");
        arg_strs.push_back(fs::absolute(work_dir)); // 使用 work_dir 作为根目录
        
        arg_strs.push_back("--user");
        arg_strs.push_back("65534"); // inside: nobody
        arg_strs.push_back("--group");
        arg_strs.push_back("65534"); // inside: nogroup
        arg_strs.push_back("--rw"); 

        
        arg_strs.push_back("--cwd");
        arg_strs.push_back("/"); // 设为根目录

        // --- 挂载系统目录 (只读) ---
        // 类似于之前的 perform_mounts，但在命令行指定
        // 格式: --bindmount_ro <host_path>:[container_path]
        std::vector<std::string> ro_mounts = {
            "/lib", "/lib64", "/usr", "/bin", "/etc/alternatives" // 有些系统java需要
        };
        
        for (const auto& m : ro_mounts) {
            // 简单检查宿主机是否存在，存在则挂载
            struct stat st;
            if (stat(m.c_str(), &st) == 0) {
                arg_strs.push_back("-R");
                arg_strs.push_back(m);
            }
        }

        arg_strs.push_back("-T");

        arg_strs.push_back("/dev");

        // --- 资源限制 (从 RlimitConfig 转换) ---
        arg_strs.push_back("--use_cgroupv2");
        
        // 时间限制 (秒)
        arg_strs.push_back("--time_limit");
        arg_strs.push_back(std::to_string((rlimit.max_time_limit_sec + 999) / 1000 + 1)); // 稍微放宽一点给 nsjail 自身开销

        // 内存限制 (MB)
        arg_strs.push_back("--cgroup_mem_max");
        arg_strs.push_back(std::to_string(rlimit.max_mem_limit_mb  * 1024 * 1024)); 

        arg_strs.push_back("--rlimit_as");
        arg_strs.push_back(std::to_string(rlimit.max_mem_limit_mb)); 


        arg_strs.push_back("--cgroup_pids_max");
        arg_strs.push_back(std::to_string(rlimit.max_process_num_limit));

        // 栈大小 (MB)
        arg_strs.push_back("--rlimit_stack");
        arg_strs.push_back(std::to_string(rlimit.max_stack_limit_mb));

        // 进程数
        arg_strs.push_back("--cgroup_pids_max");
        arg_strs.push_back(std::to_string(rlimit.max_process_num_limit));
        
        // 输出大小限制 (防止刷屏撑爆硬盘) (MB)
        arg_strs.push_back("--rlimit_fsize");
        arg_strs.push_back("32"); 


        std::vector<std::string> syscalls = oj::SeccompRules::get_allowed_syscalls(language);
        
        // 2. 拼接成字符串: "read, write, open, ..."
        std::string syscall_list;
        for (size_t i = 0; i < syscalls.size(); ++i) {
            syscall_list += syscalls[i];
            if (i < syscalls.size() - 1) syscall_list += ", ";
        }

        // 3. 构建 nsjail 策略字符串
        // 含义: 定义策略'def', 允许列表中的调用, 其他所有调用直接 KILL
        std::string policy = "POLICY def { ALLOW { " + syscall_list + " } } USE def DEFAULT LOG";

        arg_strs.push_back("--seccomp_string");
        arg_strs.push_back(policy);

        arg_strs.push_back("--seccomp_log");
        // --- 执行命令 ---
        arg_strs.push_back("--"); // 分隔符
        arg_strs.push_back(binary_path_in_chroot);

        
        // 添加用户参数 (主要用于 SPJ)
        for (const auto& arg : args) {
            arg_strs.push_back(arg);
        }

        // --- 转换为 char* ---
        for (const auto& s : arg_strs) {
            argv.push_back(const_cast<char*>(s.c_str()));
            std::cout << s << " ";
        }
        argv.push_back(nullptr);

        // 3. 执行 nsjail
        execv(nsjail_path_.c_str(), argv.data());

        
        // 失败
        perror("execv nsjail failed");
        _exit(127);
    }

    // ================= 父进程 =================

    int status;
    struct rusage usage;
    
    // 等待 nsjail 退出
    wait4(pid, &status, 0, &usage);
    
    auto end_time = std::chrono::steady_clock::now();

    // --- 结果收集 ---
    result.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
    // 注意: usage.ru_maxrss 返回的是 nsjail 及其子进程的内存，可能不准
    // 最好是解析 cgroup 或相信 nsjail 的限制能力
    result.memory_kb = usage.ru_maxrss; 

    result.stdout_output = oj::FileUtils::read_file(work_dir / "output.txt");
    result.stderr_output = oj::FileUtils::read_file(work_dir / "err.txt");

    // 2. 状态映射核心逻辑
    if (WIFEXITED(status)) {
       int code = WEXITSTATUS(status);
        result.exit_code = code;

        if (code == 0) {
            // 正常结束，无错误
            result.status = JudgeStatus::Accepted;
        }
        else if (code > 128) {
            // 【核心修复】 nsjail 将信号转换为 (128 + 信号值)
            int sig = code - 128;

            if (sig == SIGXCPU) {
                // CPU 时间超限
                result.status = JudgeStatus::TimeLimitExceeded;
            }
            else if (sig == SIGKILL) {
                // SIGKILL (9): 可能是 MLE (被 OOM Killer 杀) 或 TLE (被 nsjail 强杀)
                // 我们通过检查内存使用率来区分
                
                // 将 limit (MB) 转换为 KB
                long limit_kb = rlimit.max_mem_limit_mb * 1024;
                
                // 如果实际使用内存超过了限制的 90%，我们倾向于认为是 MLE
                // (注: usage.ru_maxrss 在某些系统上可能不包含子进程内存，
                //  但在 cgroup v1/v2 开启的情况下，OOM 是最常见原因)
                if (limit_kb > 0 && result.memory_kb > limit_kb * 0.9) {
                    result.status = JudgeStatus::MemoryLimitExceeded;
                } else {
                    // 内存没爆，那通常就是 nsjail 的 wall time limit 到了
                    result.status = JudgeStatus::TimeLimitExceeded;
                }
            }
            else if (sig == SIGSEGV) {
                // 段错误 (11)
                result.status = JudgeStatus::RuntimeError;
            }
            else if (sig == SIGFPE) {
                // 浮点错误 (8)
                result.status = JudgeStatus::RuntimeError;
            }
            else if (sig == SIGSYS) {
                // 危险系统调用 (31)
                result.status = JudgeStatus::DangerousSyscall;
            }
            else if (sig == SIGXFSZ) {
                // 输出超限 (25)
                result.status = JudgeStatus::RuntimeError; // 或者 OutputLimitExceeded
            }
            else {
                // 其他信号
                result.status = JudgeStatus::RuntimeError;
            }
        }
        else {
            // code 是 1~127 之间
            // 这通常是用户程序自己 return 1; 或者 exit(1);
            result.status = JudgeStatus::RuntimeError;
        }
    } 
    else if (WIFSIGNALED(status)) {
        // Case B: 被信号杀死 (Signal)
        int sig = WTERMSIG(status);
        result.exit_code = -sig; // 惯例：用负数表示信号
        std::cerr << result.exit_code  << " and " << sig << std::endl;

        if (sig == SIGXCPU) {
            // 触发了 CPU 时间软限制
            result.status = JudgeStatus::TimeLimitExceeded;
        } 
        else if (sig == SIGKILL) {
            // SIGKILL (9) 情况比较复杂，可能是 TLE，也可能是 MLE (OOM Killer)
            
            // 这里的内存单位换算很关键：rlimit 是 MB，usage 是 KB
            // 如果实际内存接近了限制 (例如超过了限制的 95%)，我们判为 MLE
            long limit_kb = rlimit.max_mem_limit_mb * 1024;
            if (result.memory_kb > limit_kb * 0.95) {
                result.status = JudgeStatus::MemoryLimitExceeded;
            } else {
                // 否则通常是 nsjail 的 --time_limit 杀死的
                result.status = JudgeStatus::TimeLimitExceeded;
            }
        } 
        else if (sig == SIGSYS) {
            // SIGSYS (31): Bad System Call
            // 这是 Seccomp 拦截了禁止的系统调用后发出的信号
            result.status = JudgeStatus::DangerousSyscall;
            
            // (可选) 为了调试，你可以追加错误信息
            // result.stderr_output += "\n[System] Blocked system call detected.";
        }
        else if (sig == SIGSEGV) {
            // 段错误 (Segfault) - 访问非法内存
            result.status = JudgeStatus::RuntimeError;
        } 
        else if (sig == SIGFPE) {
            // 浮点错误 (除以零)
            result.status = JudgeStatus::RuntimeError;
        }
        else if (sig == SIGXFSZ) {
            // 输出文件大小超出限制 (Output Limit Exceeded)
            // 我们通常归类为 RE，或者可以在 JudgeStatus 加一个 OLE
            result.status = JudgeStatus::RuntimeError; 
        }
        else {
            // 其他信号
            result.status = JudgeStatus::RuntimeError;
        }
    } 
    else {
        // Case C: 其他未知状态
        result.status = JudgeStatus::InternalError;
    }

    return result;
}


bool SandboxRunner::setup_workdir(const fs::path& work_dir) {
    // 1. 创建根工作目录 (如果 FileUtils::createDirectory 不是递归的, 
    //    你需要先创建 work_dir 本身)
    if(!fs::exists(work_dir)){
        if (!oj::FileUtils::create_directory(work_dir.string())) {
            std::cerr << "Failed to create root work_dir: " << work_dir << std::endl;
            return false;
        }
    }
    
    // if (chown(work_dir.c_str(), CONTAINER_UID, CONTAINER_GID) == -1) {
    //     // 如果是非 root 运行可能会失败，但这在 sudo 下是必须的
    //     // perror("chown work_dir failed"); 
    //         std::cerr << " setup_workdir Failed to create root work_dir: " << work_dir << std::endl;
    // }

    // 2. 创建 chroot 内部的挂载点目录
    // (来自你的 container.cpp)
    std::vector<fs::path> mount_dirs = {
        work_dir / "lib",
        work_dir / "lib64",
        work_dir / "usr" / "lib",
        work_dir / "bin",
        work_dir / "usr" / "bin",
        // work_dir / "proc",
        work_dir / "etc"
    };

    for (const auto& dir : mount_dirs) {
        // (假设 FileUtils::create_directory 是递归的, 像 mkdir -p)
        if (!oj::FileUtils::create_directory(dir.string())) {
            std::cerr << "Failed to create mount point: " << dir << std::endl;
            // (我们不立即返回, 尝试创建所有)
        }
    }

    // 3. 创建空的 I/O 文件 (修复了你的循环 Bug)
    //    这些文件将用于重定向
    std::vector<fs::path> io_files = {
        work_dir / "input.txt",    // (稍后每个 test case 会重写)
        work_dir / "output.txt",   // (sandbox 会写入)
        work_dir / "err.txt",      // (sandbox 会写入)
        work_dir / "compile_err.txt" // (Compiler 会写入)
    };

    for (const auto& file : io_files) {
        // // 使用 fstream 来 "touch" 文件 (创建/截断)
        // // (修复 Bug: 不应该在循环中 return true)
        // std::ofstream create_file(file);
        // if (!create_file.is_open()) {
        //     std::cerr << "Failed to create I/O file: " << file << std::endl;
        //     return false; // 如果连一个文件都创建失败, 整个环境都是无效的
        // }
        // create_file.close();

        int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (fd == -1) return false;
        close(fd);
        chmod(file.c_str(), 0666); // 确保任何人可写
    }

    return true;
}


} // namespace oj