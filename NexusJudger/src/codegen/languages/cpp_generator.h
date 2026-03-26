#pragma once
#include "language_strategy.h"

namespace oj {

class CppGenerator : public LanguageStrategy {
public:
    std::string get_template_name() const override { return "cpp_driver.tpl"; }
    
    std::string gen_read_input(const MethodInfo& info) override;
    std::string gen_args(const MethodInfo& info) override;
    std::string gen_declarations(const MethodInfo& info) override;
    std::string gen_return_type(const std::string& type) override;
    std::string gen_helpers() override;

private:
    std::string map_type(const std::string& type);
    std::string get_serializer_code(); // 这里放那个巨大的字符串
};

}