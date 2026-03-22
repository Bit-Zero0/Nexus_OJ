#pragma once

#include <string>
#include <vector>
#include <map>

namespace oj {

class SeccompRules {
public:
    /**
     * @brief 获取指定语言允许的系统调用白名单
     * @param language 语言名称 (e.g., "c", "cpp", "python", "java")
     * @return 系统调用 ID 列表
     */
    // static std::vector<int> get_allowed_syscalls(const std::string& language);

    static std::vector<std::string> get_allowed_syscalls(const std::string& language);
private:
    // // 所有语言都必须允许的基础规则 (read, write, exit, mmap...)
    // static const std::vector<int> BASE_SYSCALLS;
    
    // // 特定语言的 *额外* 规则
    // static const std::map<std::string, std::vector<int>> LANGUAGE_EXTENSIONS;

    // 所有语言都必须允许的基础规则 (read, write, exit, mmap...)
    static const std::vector<std::string> BASE_SYSCALLS;

    // 特定语言的 *额外* 规则
    static const std::map<std::string, std::vector<std::string>> LANGUAGE_EXTENSIONS;

};

} // namespace oj