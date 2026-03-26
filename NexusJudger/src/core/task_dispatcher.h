#pragma once
#include <memory>
#include <filesystem>
#include "../common/types.h"
#include "judge_handler.h"

namespace oj {

class TaskDispatcher {
public:
    // 工厂方法：根据 task 的 judge_mode 分发并创建对应的 Handler
    static std::unique_ptr<JudgeHandler> dispatch(const JudgeTask& task, const std::filesystem::path& work_dir);
};

} // namespace oj
