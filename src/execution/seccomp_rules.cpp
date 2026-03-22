#include "seccomp_rules.h"
#include <seccomp.h> // 必须包含
#include <vector>
#include <iostream>

namespace oj {

// 1. 基础规则：所有程序运行的底座
// const std::vector<int> SeccompRules::BASE_SYSCALLS = {
//     // SCMP_SYS(read), SCMP_SYS(write), SCMP_SYS(readv), SCMP_SYS(writev),
//     // SCMP_SYS(close), SCMP_SYS(fstat), SCMP_SYS(lseek), 
//     // //SCMP_SYS(dup), SCMP_SYS(dup2),
//     // SCMP_SYS(open),  SCMP_SYS(openat) , SCMP_SYS(faccessat),
//     // SCMP_SYS(mmap), SCMP_SYS(mprotect), SCMP_SYS(munmap), SCMP_SYS(brk),
//     // SCMP_SYS(access), SCMP_SYS(execve), SCMP_SYS(exit_group), SCMP_SYS(exit),
//     // SCMP_SYS(arch_prctl), SCMP_SYS(getrandom), SCMP_SYS(sysinfo),
//     // SCMP_SYS(uname), SCMP_SYS(getuid), SCMP_SYS(getgid), SCMP_SYS(getpid),
//     // SCMP_SYS(clock_gettime), SCMP_SYS(time),
//     // // 如果使用 C++ iostream, 还需要 futex
//     // SCMP_SYS(futex),

//     SCMP_SYS(execve),
//     SCMP_SYS(access),
//     SCMP_SYS(arch_prctl),
//     SCMP_SYS(brk),
//     SCMP_SYS(clock_gettime),
//     SCMP_SYS(close),
//     SCMP_SYS(exit_group),
//     SCMP_SYS(faccessat),
//     SCMP_SYS(fstat),
//     SCMP_SYS(futex),
//     SCMP_SYS(getrandom),
//     SCMP_SYS(lseek),
//     SCMP_SYS(mmap),
//     SCMP_SYS(mprotect),
//     SCMP_SYS(munmap),
//     SCMP_SYS(newfstatat),
//     SCMP_SYS(pread64),
//     SCMP_SYS(prlimit64),
//     SCMP_SYS(read),
//     SCMP_SYS(readlink),
//     SCMP_SYS(readv),
//     SCMP_SYS(rseq),
//     SCMP_SYS(set_robust_list),
//     SCMP_SYS(set_tid_address),
//     SCMP_SYS(write),
//     SCMP_SYS(writev),
//     SCMP_SYS(open),     // 允许 open 系统调用
//     SCMP_SYS(openat),
// };

// 2. 语言扩展规则表
// const std::map<std::string, std::vector<int>> SeccompRules::LANGUAGE_EXTENSIONS = {
//     // C/C++: 极其严格，基本只需要基础规则
//     {"c", {}},
//     {"cpp", {}},

    // // Python: 需要文件读取(import), 动态加载, 目录列表等
    // {"python", {
    //     SCMP_SYS(openat), SCMP_SYS(open), // 打开 .py 文件
    //     SCMP_SYS(stat), SCMP_SYS(newfstat), // 检查文件状态
    //     SCMP_SYS(readlink), SCMP_SYS(readlinkat), // 解析符号链接
    //     SCMP_SYS(getdents64), // 扫描目录 (import 需要)
    //     SCMP_SYS(getcwd),
    //     SCMP_SYS(fcntl),
    //     SCMP_SYS(ioctl), // TTY 相关
    //     SCMP_SYS(rt_sigaction), SCMP_SYS(rt_sigprocmask), // 信号处理
    //     SCMP_SYS(prlimit64), // Python 解释器可能会检查资源
    //     SCMP_SYS(set_tid_address), SCMP_SYS(set_robust_list),
    //     SCMP_SYS(epoll_create1), SCMP_SYS(epoll_ctl) // 有些 Python 版本需要事件循环支持
    // }},

    // // Java (示例): 需要线程、网络(本地)等，非常复杂
    // {"java", {
    //     SCMP_SYS(clone), SCMP_SYS(vfork), // 线程创建
    //     SCMP_SYS(openat), SCMP_SYS(open),
    //     SCMP_SYS(stat), SCMP_SYS(lstat),
    //     SCMP_SYS(readlink),
    //     SCMP_SYS(socket), SCMP_SYS(connect), // JVM 启动即便不用网络也可能初始化 socket
    //     SCMP_SYS(getsockopt), SCMP_SYS(setsockopt),
    //     SCMP_SYS(prctl),
    //     SCMP_SYS(sched_getaffinity), SCMP_SYS(sched_yield),
    //     SCMP_SYS(kill), SCMP_SYS(tgkill) // 垃圾回收信号
    // }}
// };

// std::vector<int> SeccompRules::get_allowed_syscalls(const std::string& language) {
//     // 1. 复制基础规则
//     std::vector<int> allowed = BASE_SYSCALLS;

//     // 2. 查找并合并特定语言的规则
//     auto it = LANGUAGE_EXTENSIONS.find(language);
//     if (it != LANGUAGE_EXTENSIONS.end()) {
//         allowed.insert(allowed.end(), it->second.begin(), it->second.end());
//     } 
//     // 默认回退 (如果语言未定义，为了安全，可能只给基础，或者给 Python 级别的宽容度)
//     // 这里我们选择只给基础，或者你可以定义一个 "default" 键
//     else if (language == "python3") { // 兼容别名
//          auto py = LANGUAGE_EXTENSIONS.at("python");
//          allowed.insert(allowed.end(), py.begin(), py.end());
//     }

//     return allowed;
// }



// 1. 基础规则 (C/C++ 够用)
    // "execve", "access", "arch_prctl", "brk", "clock_gettime", "close",
    // "exit_group", "faccessat", "futex", "getrandom", "lseek",
    // "mmap", "mprotect", "munmap", "pread64", "prlimit64",
    // "read", "readlink", "readv", "rseq", "set_robust_list", 
    // "set_tid_address", "write", "writev", "open", "openat", 
    // "newfstat", "ioctl" ,"wait4" , "unlink" , "clone3", "rt_sigaction", 
    // "fcntl", "rt_sigprocmask" , "newfstatat"

const std::vector<std::string> SeccompRules::BASE_SYSCALLS = {
    "execve", "access", "arch_prctl", "brk", "clock_gettime", "close", "exit_group", 
    "faccessat", "futex", "getrandom", "lseek", "mmap", "mprotect", "munmap", "pread64", 
    "prlimit64", "read", "readlink", "readv", "rseq" , "set_robust_list", "set_tid_address", 
    "write", "writev", "open", "openat", "newfstat", "ioctl" ,"wait4" , "unlink" , "clone3", 
    "rt_sigaction", "rt_sigprocmask" , "newfstatat"
};

// 2. 语言扩展
const std::map<std::string, std::vector<std::string>> SeccompRules::LANGUAGE_EXTENSIONS = {
    {"c", {}},
    {"cpp", {}},
    
    // Python 需要更多文件操作和解释器相关的调用
    {"python", {
        "getcwd", "getuid" , "getgid","geteuid","getegid", "gettid", "getdents64", "readlinkat",
        "sysinfo", "dup", "dup2", "pipe2", "sysinfo" ,"statx"
    }},
    
    // Java (如果以后支持)
    {"java", {
        "clone", "vfork", "socket", "connect", "getsockopt", "setsockopt",
        "prctl", "sched_getaffinity", "sched_yield", "kill", "tgkill"
    }}
};

std::vector<std::string> SeccompRules::get_allowed_syscalls(const std::string& language) {
    std::vector<std::string> allowed = BASE_SYSCALLS;
    
    // 查找特定语言
    std::string query_lang = language;
    if (query_lang == "python3") query_lang = "python";

    auto it = LANGUAGE_EXTENSIONS.find(query_lang);
    if (it != LANGUAGE_EXTENSIONS.end()) {
        allowed.insert(allowed.end(), it->second.begin(), it->second.end());
    }
    // 如果没找到，这就只使用 BASE_SYSCALLS (安全兜底)

    return allowed;
}





















} // namespace oj