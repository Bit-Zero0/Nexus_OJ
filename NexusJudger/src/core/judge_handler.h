#pragma once

#include "../common/types.h"

namespace oj {

class JudgeHandler {
public:
    virtual ~JudgeHandler() = default;
    
    /**
     * @brief [核心] 执行判题
     *
     * 运行并返回最终的 JudgeReport
     */
    virtual oj::JudgeReport run() = 0;
};

} // namespace oj
