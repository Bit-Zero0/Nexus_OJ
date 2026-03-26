#include "compiler.h"
#include "../utils/file_utils.h" // 依赖 file_utils 来写文件

#include <stdexcept>    // for std::runtime_error
#include <thread>         
#include <vector>
#include <iostream>     // for perror

// --- Unix Headers ---
#include <unistd.h>     // for pipe, fork, execv, dup2, close, _exit
#include <sys/wait.h>   // for waitpid
#include <fcntl.h>      // for open
#include <cstring>      // for strerror
#include <errno.h>      // for errno

namespace oj {

/**
 * @brief (辅助) 从管道读取所有数据直到 EOF
 */
static void read_from_pipe_compiler(int fd, std::string& out_buffer) {
    char buffer[4096];
    ssize_t count;
    while ((count = read(fd, buffer, sizeof(buffer))) > 0) {
        out_buffer.append(buffer, count);
    }
    close(fd); // 关闭读端
}

std::string Compiler::get_source_filename(const std::string& language , const std::string& file_name) {
    if (language == "cpp") return file_name + ".cpp";
    if (language == "rust") return file_name + ".rs";
    if (language == "c") return file_name + ".c";
    if (language == "python") return file_name + ".py";

    // (可以添加 java, python 等)
    throw std::runtime_error("Unsupported language for source: " + language);
}

std::string Compiler::get_binary_filename(const std::string& submission_id) {
    // (Java .class 文件比较特殊, 这里我们假设是编译型语言)
    // 统一使用一个名称, 方便 sandbox_runner 调用
    return submission_id;
}


CompileResult Compiler::compile(
    const oj::JudgeTask& task,
    const fs::path& work_dir) 
{
    CompileResult result{};
    
    // 1. 确定文件路径
    std::string source_filename, binary_filename;
    try {
        source_filename = get_source_filename(task.language , task.submission_id);
        binary_filename = get_binary_filename(task.submission_id);
    } catch (const std::exception& e) {
        result.success = false;
        result.error_message = e.what();
        return result;
    }
    
    std::string source_path = work_dir / source_filename;
    std::string binary_path = work_dir / binary_filename;
    result.binary_path = binary_path; // 预设路径

    // 2. 将源代码写入临时文件
    if (!FileUtils::write_file(source_path, task.code)) {
        result.success = false;
        result.error_message = "Failed to write source code to file: " + source_path;
        return result;
    }

    // 3. 构建编译命令
    // (这是 C++ vector<string> -> C-style vector<char*>)
    std::vector<std::string> args;
    if (task.language == "cpp") {
        // -O2 开启优化, -static 静态链接 (减少沙盒中 bind mount 库的麻烦)
        args = {"/usr/bin/g++", source_path, "-o", binary_path, "-std=c++17", "-O2"};
    } else if (task.language == "rust") {
        args = {"/usr/bin/rustc", source_path, "-o", binary_path, "-C", "opt-level=2"};
    } else if (task.language == "c") {
        args = {"/usr/bin/gcc", source_path, "-o", binary_path, "-std=c11", "-O2", };
    } else if (task.language == "python" || task.language == "python3"){
        // nothing
        result.success = true;
        return result;
    } 
    else {
        result.success = false;
        result.error_message = "Unsupported language for compilation: " + task.language;
        return result;
    }
    
    std::vector<char*> argv;
    for (const std::string& s : args) {
        argv.push_back(const_cast<char*>(s.c_str()));
    }
    argv.push_back(nullptr); // execv 需要 NULL 结尾

    // 4. 运行编译命令 (使用 fork/exec/pipe 捕获输出)
    int exit_code = run_command(argv, result.error_message);
    
    // 5. 检查结果
    if (exit_code == 0) {
        result.success = true;
    } else {
        result.success = false;
        // error_message 已经在 run_command 中被填充
        if (result.error_message.empty()) {
            result.error_message = "Compiler exited with non-zero code: " + std::to_string(exit_code);
        }
    }
    
    return result;
}


int Compiler::run_command(const std::vector<char*>& argv, std::string& captured_output) {
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1) {
        captured_output = "Failed to create pipe: " + std::string(strerror(errno));
        return -1;
    }
    
    pid_t pid = fork();
    if (pid == -1) {
        captured_output = "fork() failed: " + std::string(strerror(errno));
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return -1;
    }

    if (pid == 0) {
        // --- 子进程 (编译器) ---
        close(pipe_fd[0]); // 关闭读端
        
        // 重定向 stdout 和 stderr 到管道的写端
        dup2(pipe_fd[1], STDOUT_FILENO);
        dup2(pipe_fd[1], STDERR_FILENO);
        
        close(pipe_fd[1]);
        
        // 执行编译器 (e.g., /usr/bin/g++)
        execv(argv[0], argv.data());
        
        // 如果 execv 返回, 说明失败了
        perror("execv(compiler) failed");
        _exit(127); // 127 = command not found
    }
    
    // --- 父进程 (Judger 工作线程) ---
    close(pipe_fd[1]); // 关闭写端
    
    // 在单独的线程中读取编译器的所有输出 (stdout + stderr)
    // 这是为了防止如果编译器输出过多, 填满管道缓冲区导致死锁
    std::thread output_reader(read_from_pipe_compiler, pipe_fd[0], std::ref(captured_output));
    
    int status;
    waitpid(pid, &status, 0); // 阻塞等待编译器进程结束
    
    output_reader.join(); // 等待读取线程完成
    
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status); // 返回编译器的退出码 (0 为成功)
    }
    
    return -1; // 异常终止
}

} // namespace oj