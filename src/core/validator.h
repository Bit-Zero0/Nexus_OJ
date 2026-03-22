#pragma once

#include <string>
#include <vector>
#include "../common/types.h"

namespace oj {

class Validator {
public:
    /**
     * @brief 验证用户输出是否正确
     * @param user_out 用户的 stdout
     * @param standard_out 标准答案 output
     * @param config 验证策略配置
     * @return true (AC), false (WA)
     */
    static bool validate(const std::string& user_out, 
                         const std::string& standard_out, 
                         const JudgeConfig& config);

private:
    // --- 内部流水线 ---

    // 1. 切分 (Tokenize): 将大字符串切分为单词/数字数组
    static std::vector<std::string> tokenize(const std::string& str);

    // 2. 浮点比较逻辑
    static bool compare_floats(const std::vector<std::string>& user_tokens, 
                               const std::vector<std::string>& std_tokens, 
                               const JudgeConfig& config);
                                     
    // 3. 文本比较逻辑
    static bool compare_strings(std::vector<std::string> user_tokens, 
                                std::vector<std::string> std_tokens, 
                                const JudgeConfig& config);
};

} // namespace oj