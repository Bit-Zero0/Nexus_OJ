#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include "../common/types.h"


namespace fs = std::filesystem;

namespace oj {

/**
 * @brief 封装编译操作的结果
 */
struct CompileResult {
    bool success;                   // 是否编译成功
    std::string binary_path;        // 编译后的可执行文件路径
    std::string error_message;      // 编译器的 stderr/stdout 输出 (错误信息)
};

/**
 * @brief 负责将内存中的源代码字符串编译为磁盘上的可执行文件
 *
 * 通过 fork/exec 调用宿主机的编译器 (e.g., g++)。
 */
class Compiler {
public:
    Compiler() = default;

    /**
     * @brief 编译源代码
     *
     * @param language 语言 (e.g., "cpp", "rust", "c")
     * @param code 源代码字符串
     * @param work_dir 应该在哪个目录中执行编译 (e.g., /tmp/run-123/)
     * @return CompileResult 包含成功状态、二进制路径和错误信息
     */
    static CompileResult compile(
        const oj::JudgeTask& task,
        const fs::path& work_dir
    );

private:
    /**
     * @brief (辅助) 运行一个本地命令并捕获其输出
     * @param argv 完整的 C 风格参数列表 (e.g., {"g++", "main.cpp", "-o", "a.out", NULL})
     * @param captured_output [out] 进程的 stdout 和 stderr
     * @return 进程的退出码 (0 为成功)
     */
    static int run_command(const std::vector<char*>& argv, std::string& captured_output);

    /**
     * @brief (辅助) 根据语言构建 C++ 源代码的文件名
     */
    static std::string get_source_filename(const std::string& language , const std::string& file_name);

    /**
     * @brief (辅助) 根据语言构建编译后的二进制文件名
     */
    static std::string get_binary_filename(const std::string& language);
};

} // namespace oj