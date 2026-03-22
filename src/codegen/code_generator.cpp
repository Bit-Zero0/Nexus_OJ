#include "code_generator.h"
#include "../utils/file_utils.h"
#include <iostream>
#include <sstream>

namespace oj {

CodeGenerator::CodeGenerator(const std::string& template_dir) {
    if (template_dir.empty()) {
        template_dir_ = fs::current_path() / "src/codegen/templates"; 
    } else {
        template_dir_ = template_dir;
    }

    // 【注册策略】 以后加 Rust 只需在这里加一行
    strategies_["cpp"] = std::make_shared<CppGenerator>();
    strategies_["python"] = std::make_shared<PythonGenerator>();
    strategies_["python3"] = strategies_["python"]; // 别名支持
}

std::string CodeGenerator::generate(const std::string& language, 
                                    const std::string& user_code, 
                                    const std::string& function_details_json) 
{
    // 1. 查找策略
    auto it = strategies_.find(language);
    if (it == strategies_.end()) {
        std::cerr << "Unsupported language: " << language << std::endl;
        return "";
    }
    auto strategy = it->second;

    // 2. 加载模板
    std::string tpl = load_template(strategy->get_template_name());
    if (tpl.empty()) return "";

    // 3. 解析元数据
    MethodInfo info = parse_method_info(function_details_json);

    // 4. 【核心】 使用策略生成代码片段
    std::string read_input_code = strategy->gen_read_input(info);
    std::string args_code = strategy->gen_args(info);
    std::string decl_code = strategy->gen_declarations(info);
    std::string ret_type = strategy->gen_return_type(info.return_type);
    std::string helpers = strategy->gen_helpers();

    // 5. 替换模板
    tpl = replace_all(tpl, "{{USER_CODE}}", user_code);
    tpl = replace_all(tpl, "{{FUNCTION_NAME}}", info.name);
    
    tpl = replace_all(tpl, "{{READ_INPUT}}", read_input_code);
    tpl = replace_all(tpl, "{{ARGS}}", args_code);
    
    // 替换可选部分 (如果模板里没有这些占位符，replace_all 也就什么都不做，这很好)
    tpl = replace_all(tpl, "{{DECLARATIONS}}", decl_code);
    tpl = replace_all(tpl, "{{RETURN_TYPE}}", ret_type);
    tpl = replace_all(tpl, "{{HELPERS}}", helpers);

    return tpl;
}

MethodInfo CodeGenerator::parse_method_info(const std::string& json_str) {
    MethodInfo info;
    try {
        auto j = json::parse(json_str);
        info.name = j.at("function_name").get<std::string>();
        info.return_type = j.at("return_type").get<std::string>();
        
        for (const auto& p : j.at("params")) {
            info.params.push_back({
                p.at("name").get<std::string>(),
                p.at("type").get<std::string>()
            });
        }
    } catch (const std::exception& e) {
        std::cerr << "CodeGen JSON Parse Error: " << e.what() << std::endl;
    }
    return info;
}

std::string CodeGenerator::load_template(const std::string& language) {
    std::string filename;
    if (language == "cpp") filename = "cpp_driver.tpl";
    else if (language == "python") filename = "py_driver.tpl";
    else return "";

    fs::path full_path = template_dir_ / filename;
    
    // 【调试】 打印一下它到底在找哪里
     std::cout << "[DEBUG] Loading template from: " << full_path << std::endl;

    if (!fs::exists(full_path)) {
        std::cerr << "[Error] Template file not found: " << full_path << std::endl;
        return "";
    }

    return FileUtils::read_file(full_path.string());
}

std::string CodeGenerator::replace_all(std::string str, const std::string& from, const std::string& to) {
    size_t start_pos = 0;
    while((start_pos = str.find(from, start_pos)) != std::string::npos) {
        str.replace(start_pos, from.length(), to);
        start_pos += to.length();
    }
    return str;
}







} // namespace oj