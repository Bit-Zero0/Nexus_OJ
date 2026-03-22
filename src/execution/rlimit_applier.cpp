#include "rlimit_applier.h" // (假设你把上面的代码保存为 RlimitConfig.h)

#include <sys/resource.h>
#include <iostream>
#include <string.h>
#include <errno.h>

namespace oj {

// apply_rlimit: 应用所有限制
bool RlimitApplier::apply(const oj::RlimitConfig& config) {
    
    // 1. CPU 时间 (秒)
    // (rlimit_cpu 限制的是“““纯CPU”””时间, 而非墙上时间)
    // 我们使用您新添加的 max_cpu_time 字段
    rlim_t cpu_sec = (rlim_t)config.max_cpu_time;
    struct rlimit cpu_limit = { cpu_sec, cpu_sec };
    if (setrlimit(RLIMIT_CPU, &cpu_limit) == -1) {
        std::cerr << "[Child] setrlimit(RLIMIT_CPU) failed: " << strerror(errno) << std::endl;
        return false;
    }

    // 2. 内存 (虚拟内存)
    // (使用 max_mem_limit_mb, 单位 MB -> Bytes)
    rlim_t mem_bytes = (rlim_t)config.max_mem_limit_mb * 1024 * 1024; 
    struct rlimit mem_limit = { mem_bytes, mem_bytes };
    if (setrlimit(RLIMIT_AS, &mem_limit) == -1) {
        std::cerr << "[Child] setrlimit(RLIMIT_AS) failed: " << strerror(errno) << std::endl;
        return false;
    }

    // 3. 栈大小
    
    // (使用 max_stack_limit_mb, 单位 MB -> Bytes)
    rlim_t stack_bytes = (rlim_t)config.max_stack_limit_mb * 1024 * 1024;
    struct rlimit stack_limit = { stack_bytes, stack_bytes };
    if (setrlimit(RLIMIT_STACK, &stack_limit) == -1) {
        std::cerr << "[Child] setrlimit(RLIMIT_STACK) failed: " << strerror(errno) << std::endl;
        return false;
    }

    // 4. 进程数
    // (使用 max_process_num_limit)
    // rlim_t nproc = (rlim_t)config.max_process_num_limit;
    // struct rlimit nproc_limit = { nproc, nproc };
    // if (setrlimit(RLIMIT_NPROC, &nproc_limit) == -1) {
    //     std::cerr << "[Child] setrlimit(RLIMIT_NPROC) failed: " << strerror(errno) << std::endl;
    //     return false;
    // }

    // 5. 文件描述符
    // (使用 max_fd_num_limit)
    rlim_t nofile = (rlim_t)config.max_fd_num_limit;
    struct rlimit fd_limit = { nofile, nofile };
    if (setrlimit(RLIMIT_NOFILE, &fd_limit) == -1) {
        std::cerr << "[Child] setrlimit(RLIMIT_NOFILE) failed: " << strerror(errno) << std::endl;
        return false;
    }

    // 注意：
    // RlimitConfig 中的 'max_time_limit_sec' (墙上时间) 
    // *不能* 通过 setrlimit 来设置。
    // 墙上时间限制是通过 CgroupConfig (cpu.max) 
    // 或者在 SandboxRunner::run 中使用 wait4 之后的计时器来强制执行的。
    // RlimitApplier 只负责 setrlimit() 系统调用。
    
    return true;
}


} // namespace oj