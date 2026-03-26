#pragma once

#include "../common/types.h"
#include "../execution/compiler.h"
#include "../execution/sandbox_runner.h"
#include "validator.h"
#include <filesystem>
#include <string>
#include <memory> // for std::shared_ptr
#include "judge_handler.h"

namespace fs = std::filesystem;

namespace oj {

/**
 * @brief ACM 模式的业务逻辑处理器
 *
 * 负责解析、循环、运行和裁决所有 ACM 测试用例。
 */
class AcmHandler : public JudgeHandler {
public:
    /**
     * @param task 包含所有信息的 JudgeTask DTO
     * @param compile_result 编译器的输出
     * @param work_dir 任务的根工作目录 (e.g., /tmp/oj/sub-123)
     */
    AcmHandler(const oj::JudgeTask& task, 
            //    const oj::CompileResult& compile_result, 
               const fs::path& work_dir);

    /**
     * @brief [核心] 执行判题
     *
     * 循环所有测试用例，运行沙盒，并返回最终的 JudgeReport
     */
    oj::JudgeReport run();

private:
    /**
     * @brief (辅助) 裁决单个沙盒运行结果
     * @param run_result 沙盒的原始输出 (stdout, time, memory...)
     * @param tc 标准答案
     * @return JudgeStatus (AC, WA, TLE, RE, MLE)
     */
    oj::JudgeStatus check_single_case(
        const oj::SingleTestResult& run_result, 
        const oj::AcmTestCase& tc
    );


    bool compile_spj();


    bool prepare_spj();

    // SPJ 语言的配置描述符
    struct SpjProfile {
        bool need_compile;          // 是否需要编译 (cpp=true, python=false)
        std::string src_filename;   // 源码文件名 (spj.cpp, spj.py)
        std::string run_command;    // 沙盒内执行的命令 (/spj, /usr/bin/python3)
        std::vector<std::string> pre_args; // 命令的前置参数 (Python需要 ["/spj.py"])
    };



    JudgeStatus run_spj_check(const std::string& input_file, 
                            const std::string& user_output_file, 
                            const std::string& answer_file);

    // 【新增】 获取指定语言的配置
    SpjProfile get_spj_profile(const std::string& lang);

private:
    // --- 成员变量 ---
    const oj::JudgeTask& task_;
    // const oj::CompileResult& compile_result_;
    const fs::path& work_dir_;
    std::string spj_binary_path_;
    
    // AcmHandler 拥有一个 SandboxRunner 实例
    oj::Compiler compiler_;
    oj::SandboxRunner runner_; 
    
    std::vector<oj::AcmTestCase> test_cases_; // 存储解析后的测试用例
    std::vector<std::string> spj_extra_args_; // 额外的执行参数
};

} // namespace oj