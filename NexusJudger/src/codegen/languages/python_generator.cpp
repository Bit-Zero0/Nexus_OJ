#include "python_generator.h"
#include <sstream>

namespace oj {

std::string PythonGenerator::gen_read_input(const MethodInfo& info) {
    std::stringstream ss;
    for (const auto& p : info.params) {
        // 变量名
        std::string var_name = "arg_" + p.name;
        std::string raw_var = "raw_" + p.name;

        // Step 1: 读取并解析 JSON (lines[idx])
        ss << "    if idx >= len(lines): return\n";
        ss << "    " << raw_var << " = json.loads(lines[idx]); idx += 1\n";

        // Step 2: 类型转换 (如果需要)
        // 我们根据 C++ 的类型名来推断 Python 的转换逻辑
        std::string cpp_type = p.type; 
        
        if (cpp_type.find("ListNode") != std::string::npos) {
            ss << "    " << var_name << " = to_listnode(" << raw_var << ")\n";
        } 
        else if (cpp_type.find("TreeNode") != std::string::npos) {
            ss << "    " << var_name << " = to_treenode(" << raw_var << ")\n";
        } 
        else {
            // 基础类型(int, string, list, bool) json.loads 直接支持，无需转换
            ss << "    " << var_name << " = " << raw_var << "\n";
        }
    }
    return ss.str();
}

std::string PythonGenerator::gen_args(const MethodInfo& info) {
    std::string args;
    for (size_t i = 0; i < info.params.size(); ++i) {
        args += "arg_" + info.params[i].name; // 使用带前缀的变量名防止冲突
        if (i < info.params.size() - 1) args += ", ";
    }
    return args;
}

}