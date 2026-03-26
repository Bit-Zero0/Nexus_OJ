#include "task_dispatcher.h"
#include "acm_handler.h"
#include "functional_handler.h"
#include <stdexcept>

namespace oj {

std::unique_ptr<JudgeHandler> TaskDispatcher::dispatch(const JudgeTask& task, const std::filesystem::path& work_dir) {
    if (task.judge_mode == JudgeMode::ACM) {
        return std::make_unique<AcmHandler>(task, work_dir);
    } else if (task.judge_mode == JudgeMode::Functional) {
        return std::make_unique<FunctionalHandler>(task, work_dir);
    }
    throw std::invalid_argument("Unsupported judge mode");
}

} // namespace oj
