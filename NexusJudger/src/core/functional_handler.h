#pragma once

#include "../common/types.h"
#include "../execution/compiler.h"
#include "../execution/sandbox_runner.h"
#include "../codegen/code_generator.h"
#include <filesystem>
#include <string>
#include <vector>
#include "judge_handler.h"

namespace fs = std::filesystem;

namespace oj {

class FunctionalHandler : public JudgeHandler {
public:
    FunctionalHandler(const oj::JudgeTask& task, 
                      const fs::path& work_dir);

    // 执行核心逻辑
    oj::JudgeReport run();

private:
    // 成员变量
    const oj::JudgeTask& task_;
    const fs::path& work_dir_;
    
    // 工具组件
    oj::CodeGenerator generator_;
    oj::Compiler compiler_;
    oj::SandboxRunner runner_;
    
    // 测试用例数据
    std::vector<oj::AcmTestCase> test_cases_;
};

} // namespace oj 