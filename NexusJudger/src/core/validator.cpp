#include "validator.h"
#include <sstream>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <iomanip> // for string conversion

namespace oj {

// 辅助：转小写
static std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

// 辅助：尝试将字符串转为 double
// 如果转换失败，返回 NAN
static double try_parse_double(const std::string& s) {
    try {
        size_t idx;
        double d = std::stod(s, &idx);
        // 确保整个字符串都被解析了 (避免 "123abc" 被解析为 123)
        if (idx != s.length()) return NAN; 
        return d;
    } catch (...) {
        return NAN;
    }
}

// 1. 切分 (Tokenize)
// 利用 stringstream 自动跳过空格、换行符，这是最符合 OJ 习惯的做法
std::vector<std::string> Validator::tokenize(const std::string& str) {
    std::istringstream iss(str);
    std::vector<std::string> tokens;
    std::string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

// 2. 浮点比较
bool Validator::compare_floats(const std::vector<std::string>& user_tokens, 
                               const std::vector<std::string>& std_tokens, 
                               const JudgeConfig& config) 
{
    if (user_tokens.size() != std_tokens.size()) return false;

    std::vector<double> user_nums;
    std::vector<double> std_nums;

    // 预分配内存，优化性能
    user_nums.reserve(user_tokens.size());
    std_nums.reserve(std_tokens.size());

    // 转换
    for (const auto& s : user_tokens) user_nums.push_back(try_parse_double(s));
    for (const auto& s : std_tokens) std_nums.push_back(try_parse_double(s));

    // 处理无序 (Sort)
    if (config.is_unordered) {
        std::sort(user_nums.begin(), user_nums.end());
        std::sort(std_nums.begin(), std_nums.end());
    }

    // 逐个比对
    for (size_t i = 0; i < user_nums.size(); ++i) {
        double u = user_nums[i];
        double s = std_nums[i];

        // 检查是否解析失败
        if (std::isnan(u) || std::isnan(s)) return false; 
        
        // 检查误差
        if (std::fabs(u - s) > config.float_epsilon) return false;
    }

    return true;
}

// 3. 字符串比较
bool Validator::compare_strings(std::vector<std::string> user_tokens, 
                                std::vector<std::string> std_tokens, 
                                const JudgeConfig& config) 
{
    if (user_tokens.size() != std_tokens.size()) return false;

    // 处理大小写
    if (config.ignore_case) {
        for (auto& s : user_tokens) s = to_lower(s);
        for (auto& s : std_tokens) s = to_lower(s);
    }

    // 处理无序
    if (config.is_unordered) {
        std::sort(user_tokens.begin(), user_tokens.end());
        std::sort(std_tokens.begin(), std_tokens.end());
    }

    return user_tokens == std_tokens;
}

// --- 主入口 ---
bool Validator::validate(const std::string& user_out, 
                         const std::string& standard_out, 
                         const JudgeConfig& config) 
{
    // 策略 1: 严格的全文比对 (如果关闭了 ignore_whitespace)
    // 注意：如果开启了 unordered 或 float，则必须强制进入 tokenize 模式
    if (!config.ignore_whitespace && !config.is_float && !config.is_unordered) {
        if (config.ignore_case) {
            return to_lower(user_out) == to_lower(standard_out);
        }
        return user_out == standard_out;
    }

    // 策略 2: Token 模式 (最常用)
    // 这一步会自动处理 "忽略首尾空白" 和 "忽略中间多余空白"
    auto user_tokens = tokenize(user_out);
    auto std_tokens = tokenize(standard_out);

    if (config.is_float) {
        return compare_floats(user_tokens, std_tokens, config);
    } else {
        return compare_strings(user_tokens, std_tokens, config);
    }
}

} // namespace oj