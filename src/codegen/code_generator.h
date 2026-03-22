#pragma once
#include <string>
#include <filesystem>
#include <map>
#include <memory>
#include "../utils/json.hpp"
#include "../common/json_serializer.h"

#include "method_info.h"
#include "languages/language_strategy.h"
#include "languages/cpp_generator.h"
#include "languages/python_generator.h"

namespace fs = std::filesystem;

namespace oj {

class CodeGenerator {
public:
    CodeGenerator(const std::string& template_dir = "");

    std::string generate(const std::string& language, 
                         const std::string& user_code, 
                         const std::string& function_details_json);

private:
    MethodInfo parse_method_info(const std::string& json_str);
    std::string load_template(const std::string& filename);
    std::string replace_all(std::string str, const std::string& from, const std::string& to);

    fs::path template_dir_;
    
    // 策略注册表
    std::map<std::string, std::shared_ptr<LanguageStrategy>> strategies_;
};

}