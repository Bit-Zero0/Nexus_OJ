#include "functional_handler.h"
#include "validator.h"
#include "../common/json_serializer.h" // for from_json
#include <iostream>
#include <algorithm>

using json = nlohmann::json;

namespace oj {

FunctionalHandler::FunctionalHandler(const oj::JudgeTask& task, 
                                     const fs::path& work_dir)
    : task_(task), 
      work_dir_(work_dir),
      // 初始化 CodeGenerator, 传入模板目录 (假设在 ../src/codegen/templates)
      // 注意: 在生产环境中，这个路径最好通过配置 Config 传入
      generator_("../src/codegen/templates") 
{
}

oj::JudgeReport FunctionalHandler::run() {
    oj::JudgeReport final_report;
    final_report.job_id = task_.submission_id;
    //final_report.job_type = task_.job_type; // 保持类型一致

    // 1. 解析测试用例
    try {
        test_cases_ = json::parse(task_.testcases_json).get<std::vector<oj::AcmTestCase>>();
    } catch (const std::exception& e) {
        final_report.overall_status = JudgeStatus::InternalError;
        final_report.compile_output = "Failed to parse testcases: " + std::string(e.what());
        return final_report;
    }

    if (!task_.function_details_json.has_value()) {
        final_report.overall_status = JudgeStatus::InternalError;
        final_report.compile_output = "Missing function_details for functional mode.";
        return final_report;
    }

    // 2. 【核心步骤】 代码生成
    std::string full_code = generator_.generate(
        task_.language,
        task_.code,
        task_.function_details_json.value()
    );

    if (full_code.empty()) {
        final_report.overall_status = JudgeStatus::InternalError;
        final_report.compile_output = "Code Generation Failed (Template not found or parsing error).";
        return final_report;
    }

    // 3. 编译
    // 我们需要构造一个临时的 Task 来欺骗编译器编译 full_code
    oj::JudgeTask compile_task = task_;
    compile_task.code = full_code; 
    
    // Functional 模式下，C++ 需要被编译成可执行文件
    oj::CompileResult compile_res = compiler_.compile(compile_task, work_dir_);

    if (!compile_res.success) {
        final_report.overall_status = JudgeStatus::CompilationError;
        final_report.compile_output = compile_res.error_message;
        return final_report;
    }

    // 4. 运行测试用例
    std::string chroot_binary_path = "/" + task_.submission_id;

    for (const auto& tc : test_cases_) {
        // a. 准备输入 (input.txt)
        // 注意: CodeGenerator 生成的驱动代码通常使用 getline 读取每一行参数
        // 所以 tc.input 应该是参数用换行符分隔的字符串
        oj::SandboxRunner::prepare_test_case_input(work_dir_.string(), tc.input);

        std::vector<std::string> run_args;
        std::string run_binary;
        if (task_.language == "python" || task_.language == "python3") {
            run_binary = "/usr/bin/python3";
            run_args.push_back(chroot_binary_path + ".py");
        } else {
            run_binary = chroot_binary_path;
        }

        // b. 运行沙盒
        oj::SingleTestResult run_result = runner_.run(
            work_dir_.string(),
            run_binary,
            task_.rlimit,
            run_args,             
            task_.language
        );

        oj::JudgeStatus tc_status;

        // c. 状态检查
        if (run_result.status != JudgeStatus::Accepted) {
            tc_status = run_result.status;
        } else {
            // d. 答案比对 (使用 Validator)
            // 驱动代码(Driver) 会负责把函数返回值序列化打印到 stdout
            // 我们只需要比对 stdout 和 tc.output 即可
            bool pass = Validator::validate(
                run_result.stdout_output, 
                tc.output, 
                task_.judge_config
            );
            tc_status = pass ? JudgeStatus::Accepted : JudgeStatus::WrongAnswer;
        }

        // e. 记录结果
        run_result.status = tc_status;
        final_report.test_results.push_back(run_result);
        final_report.max_time_ms = std::max(final_report.max_time_ms, run_result.time_ms);
        final_report.max_memory_kb = std::max(final_report.max_memory_kb, run_result.memory_kb);

        if (tc_status != JudgeStatus::Accepted) {
            final_report.overall_status = tc_status;
            return final_report;
        }
    }

    final_report.overall_status = JudgeStatus::Accepted;
    return final_report;
}

} // namespace oj