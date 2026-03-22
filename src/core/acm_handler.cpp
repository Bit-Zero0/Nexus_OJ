#include "acm_handler.h"
#include "../utils/json.hpp"         // for nlohmann::json
#include "../common/json_serializer.h" // for from_json(AcmTestCase)
#include <iostream>
#include <algorithm> // for std::max

// (确保 json_serializer.h 包含了 nlohmann/json.hpp)
using json = nlohmann::json;

namespace oj {

// (辅助函数) 裁决逻辑
// (您可以在这里实现更复杂的裁决, 比如 LTrim, RTrim)
static std::string trim_output(const std::string& str) {
    // 这是一个非常基础的 trim (只移除尾部的换行/空格)
    // 生产环境的 OJ 会有更复杂的 PE (Presentation Error) 判断
    size_t end = str.find_last_not_of(" \n\r\t");
    return (end == std::string::npos) ? "" : str.substr(0, end + 1);
}


AcmHandler::AcmHandler(const oj::JudgeTask& task, 
                    //    const oj::CompileResult& compile_result, 
                       const fs::path& work_dir)
    : task_(task), 
      work_dir_(work_dir),
      compiler_(),
      runner_() // 初始化 SandboxRunner
{
    // 构造函数可以保持为空, 或者在这里解析 test cases
}

// 【配置中心】 在这里添加新语言支持
AcmHandler::SpjProfile AcmHandler::get_spj_profile(const std::string& lang) {
    if (lang == "python" || lang == "python3") {
        return SpjProfile{
            .need_compile = false,
            .src_filename = "spj.py",
            .run_command = "/usr/bin/python3", // 沙盒内的解释器路径
            .pre_args = {"/spj.py"}            // python3 /spj.py <args...>
        };
    } 
    // 默认 C++
    else {
        return SpjProfile{
            .need_compile = true,
            .src_filename = "spj.cpp",
            .run_command = "/spj.exe", // 编译后的二进制路径
            .pre_args = {}         // 直接执行 ./spj <args...>
        };
    }
}


bool AcmHandler::prepare_spj() {
    if (!task_.spj_source_code.has_value()) return false;

    // 获取语言 (默认为 cpp)
    std::string lang = task_.spj_language.value_or("cpp");
    SpjProfile profile = get_spj_profile(lang);

    // 1. 写入源码文件 (spj.cpp 或 spj.py)
    fs::path src_path = work_dir_ / profile.src_filename;
    if (!oj::FileUtils::write_file(src_path.string(), task_.spj_source_code.value())) {
        return false;
    }

    // 2. 保存运行所需的参数，供 run_spj_check 使用
    spj_binary_path_ = profile.run_command;
    spj_extra_args_ = profile.pre_args;

    // 3. 如果需要编译 (C++ , Rust)
    if (profile.need_compile) {
        // 构造临时任务给 Compiler
        oj::JudgeTask spj_compile_task;
        spj_compile_task.language = lang;
        spj_compile_task.submission_id = "spj"; // 输出名为 "spj"
        spj_compile_task.code = task_.spj_source_code.value();

        oj::Compiler compiler;
        auto res = compiler.compile(spj_compile_task, work_dir_);
        if (!res.success) return false;
        
        // C++ 编译后，运行命令就是编译出的二进制，且需要加个 /
        spj_binary_path_ = "/" + spj_compile_task.submission_id; 
    }

    return true;
}


bool AcmHandler::compile_spj() { // todo : modify coding language
    // 我们可以重用 Compiler 模块，但要小心不要覆盖了用户的 user_binary
    // 我们把 SPJ 编译成 "spj_binary"
    
    // 这里需要稍微修改 Compiler::compile 接口或者创建一个临时的 JudgeTask 来欺骗它
    // 或者给 Compiler 加一个 compile_spj 方法
    
    // 简单示例：
    oj::JudgeTask spj_task;
    spj_task.language = "cpp"; // todo: modify
    spj_task.code = *task_.spj_source_code;
    spj_task.submission_id = "spj"; // 强制输出名为 spj_binary 的文件
    
    oj::Compiler compiler;
    auto res = compiler.compile(spj_task, work_dir_);
    
    if (res.success) {
        spj_binary_path_ = "/" + spj_task.submission_id; // chroot 内的路径
        return true;
    }
    return false;
}



oj::JudgeReport AcmHandler::run() {

    oj::JudgeReport final_report;
    final_report.job_id = task_.submission_id;


    oj::CompileResult compile_result = compiler_.compile(task_, work_dir_);

    if (!compile_result.success) {
        final_report.overall_status = JudgeStatus::CompilationError;
        final_report.compile_output = compile_result.error_message;
        return final_report;
    }


    // 1. 解析 Test Cases JSON
    try {
        // 使用我们刚在 json_serializer.h 中定义的映射
        test_cases_ = json::parse(task_.testcases_json).get<std::vector<oj::AcmTestCase>>();
    } catch (const std::exception& e) {
        final_report.overall_status = JudgeStatus::InternalError;
        final_report.compile_output = "Failed to parse testcases_json: " + std::string(e.what());
        return final_report; // 致命错误, 无法判题
    }

    if (test_cases_.empty()) {
        final_report.overall_status = JudgeStatus::InternalError;
        final_report.compile_output = "No test cases found.";
        return final_report;
    }


    if (task_.judge_method == JudgeMethod::SPJ) {
        if (!prepare_spj()) { 
            final_report.overall_status = JudgeStatus::InternalError;
            return final_report;
        } 
    }

    // 2. 循环并裁决
    for (const auto& tc : test_cases_) {
        // a. 准备 input.txt
        if (!SandboxRunner::prepare_test_case_input(work_dir_, tc.input)) {
            final_report.overall_status = JudgeStatus::InternalError;
            final_report.compile_output = "Failed to write input.txt for test case.";
            return final_report; // 致命错误
        }

        // b. 运行沙盒
        // (我们假设 compiler 总是输出 "user_binary")
        // (您在 compiler.cpp 中使用了 submission_id 作为 binary_filename)

        const std::string& binary_path = "/" + task_.submission_id ;
        //std::string binary_path = compile_result.binary_path;

        // 准备 args (Python 需要)
        std::vector<std::string> run_args;
        std::string run_binary;
        if (task_.language == "python" || task_.language == "python3") {
            run_binary = "/usr/bin/python3"; // 解释器
            const std::string python_file_path = binary_path + ".py";
            run_args.push_back(python_file_path); // 脚本路径作为参数
        } else {
            run_binary = binary_path; // 直接运行二进制
        }


        oj::SingleTestResult run_result = runner_.run(
            work_dir_,
            run_binary, 
            task_.rlimit,
            run_args,
            task_.language
        );

        // c. 裁决这一个用例
        oj::JudgeStatus tc_status;
        if (run_result.status != JudgeStatus::Accepted) { // 沙盒成功运行的 Accepted
            tc_status = run_result.status;
        }
        else{  //只有当沙盒正常退出 (Accepted) 时，才去比对答案

            if(task_.judge_method == JudgeMethod::SPJ) { 
                // 【SPJ 分支】
                // a. 必须把标准答案写入 answer.txt
                fs::path ans_path = work_dir_ / "answer.txt";
                oj::FileUtils::write_file(ans_path.string(), tc.output);

                fs::path user_out_path = work_dir_ / "user.out";

                oj::FileUtils::write_file(user_out_path.string(), run_result.stdout_output);
                

                // b. 运行 SPJ
                tc_status = run_spj_check("input.txt", "user.out", "answer.txt");
            }
            
            else {
                // 【Normal validator 分支】
                bool pass = Validator::validate(run_result.stdout_output, tc.output, task_.judge_config);
                tc_status = pass ? JudgeStatus::Accepted : JudgeStatus::WrongAnswer;
            }
        }
         

        // d. 聚合结果
        run_result.status = tc_status; // (更新 SingleTestResult 的状态)
        final_report.test_results.push_back(run_result);
        final_report.max_time_ms = std::max(final_report.max_time_ms, run_result.time_ms);
        final_report.max_memory_kb = std::max(final_report.max_memory_kb, run_result.memory_kb);

        // e. 【关键】如果失败, 立即停止
        if (tc_status != JudgeStatus::Accepted) {
            final_report.overall_status = tc_status;
            return final_report; // 停止判题, 立即返回
        }
    }

    // 3. 如果循环正常结束 (所有用例都 AC)
    final_report.overall_status = JudgeStatus::Accepted;
    return final_report;
}



oj::JudgeStatus AcmHandler::check_single_case(
    const oj::SingleTestResult& run_result, 
    const oj::AcmTestCase& tc) 
{
    // 1. 检查 TLE
    if (run_result.time_ms > task_.rlimit.max_time_limit_sec * 1000) {
        return JudgeStatus::TimeLimitExceeded;
    }
    
    // 2. 检查 RE (Exit Code)
    if (run_result.exit_code != 0) {
        if (run_result.exit_code == -1) {
             // 简单判断是否超时被杀
            if (run_result.time_ms >= task_.rlimit.max_time_limit_sec * 1000) {
                return JudgeStatus::TimeLimitExceeded;
            }
        }
        return JudgeStatus::RuntimeError;
    }

    // 3. 检查 MLE
    if (run_result.memory_kb > task_.rlimit.max_mem_limit_mb * 1024) { // 注意单位转换 MB->KB ? 
        // 这里的 max_mem_limit 在 types.h 是 int, 但含义是 MB 还是 KB? 
        // RlimitConfig 中定义是 MB (max_mem_limit_mb), 
        // 这里的 run_result.memory_kb 是 KB. 
        // 所以判断应该是: if (run_result.memory_kb > task_.rlimit.max_mem_limit_mb * 1024)
        return JudgeStatus::MemoryLimitExceeded;
    }

    // 4. 检查 WA (【核心改动：使用 Validator】)
    // 将任务中的配置传递给验证器
    bool is_correct = Validator::validate(
        run_result.stdout_output, 
        tc.output, 
        task_.judge_config
    );

    if (!is_correct) {
        return JudgeStatus::WrongAnswer;
    }

    // 5. AC
    return JudgeStatus::Accepted;
}




oj::JudgeStatus AcmHandler::run_spj_check(
    const std::string& input_file,      // e.g. "input.txt"
    const std::string& user_output_file,// e.g. "output.txt"
    const std::string& answer_file      // e.g. "answer.txt"
) {
    // 1. 给予 SPJ 宽松的资源限制
    // (SPJ 是管理员写的，通常值得信任，但为了防止死循环仍需限制)
    // 256MB 内存, 10秒时间
    RlimitConfig spj_limit{256, 10, 256, 5, 50, 12};

    // 2. 准备参数 (Testlib 风格: ./spj input output answer)
    std::vector<std::string> args = spj_extra_args_;
    
    // append: standard args (input output answer)
    args.push_back(input_file);
    args.push_back(user_output_file);
    args.push_back(answer_file);

    // 3. 运行沙盒 (运行 SPJ 程序)
    // 注意：SPJ 的 stdin 我们不关心，甚至可以为空，因为它通过文件参数读取内容
    std::string lang = task_.spj_language.value_or("cpp");
     fs::path spj_run_path = spj_binary_path_;
    if(task_.spj_language != "python")
    {
        fs::path spj_run_path = spj_binary_path_ ;
    }
    oj::SingleTestResult result = runner_.run(
        work_dir_.string(), 
        std::move(spj_run_path),  // 编译型可能是 "/spj"(可以直接运行)  ; 翻译型(python) "/usr/bin/python3" (需要使用翻译器)
        spj_limit,
        args, // 【传入参数】
        lang
    );

    // 4. 根据退出码裁决
    // Testlib 约定:
    // 0 = AC (Accepted)
    // 1 = WA (Wrong Answer)
    // 2 = PE (Presentation Error) - 现代OJ通常视作WA或单独处理
    // 其他 = Fail/RE
    
    if (result.exit_code == 0) {
        return JudgeStatus::Accepted;
    } else if (result.exit_code == 1) {
        return JudgeStatus::WrongAnswer;
    } else {
        // SPJ 崩溃或返回其他错误
        // 可以将 result.stderr_output 记录下来，那通常是 SPJ 的报错信息
        return JudgeStatus::WrongAnswer; // 或者 RuntimeError，视策略而定
    }
}


} // namespace oj