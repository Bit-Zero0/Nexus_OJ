#pragma once
#include <string>
#include <map>
#include "../method_info.h"

namespace oj {

class LanguageStrategy {
public:
    virtual ~LanguageStrategy() = default;

    // 返回对应的模板文件名 (e.g. "cpp_driver.tpl")
    virtual std::string get_template_name() const = 0;

    // 生成该语言读取输入的代码 (替换 {{READ_INPUT}})
    virtual std::string gen_read_input(const MethodInfo& info) = 0;

    // 生成该语言调用函数的参数列表 (替换 {{ARGS}})
    virtual std::string gen_args(const MethodInfo& info) = 0;

    // --- 可选钩子 (C++ 需要，Python 可能不需要) ---
    
    // 生成变量声明 (替换 {{DECLARATIONS}})
    virtual std::string gen_declarations(const MethodInfo& info) { return ""; }
    
    // 生成返回值类型定义 (替换 {{RETURN_TYPE}})
    virtual std::string gen_return_type(const std::string& type) { return ""; }
    
    // 生成辅助函数/头文件 (替换 {{HELPERS}})
    virtual std::string gen_helpers() { return ""; }
};

}