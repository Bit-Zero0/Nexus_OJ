#pragma once

#include "../common/types.h" // 包含 oj::RlimitConfig (数据 DTO)

namespace oj {

/**
 * @brief 封装 setrlimit() 系统调用
 *
 * 这是一个静态工具类，用于在子进程中应用 Rlimit 规则。
 * 它“““应用”””(Applies) RlimitConfig DTO。
 */
class RlimitApplier {
public:
    /**
     * @brief (在子进程中) 应用所有 setrlimit 限制
     * @param config (来自 types.h) 包含所有限制的数据结构
     * @return true 成功, false 失败
     */
    static bool apply(const RlimitConfig& config);
};

} // namespace oj// namespace oj