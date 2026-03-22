#pragma once
#include "language_strategy.h"

namespace oj {

class PythonGenerator : public LanguageStrategy {
public:
    std::string get_template_name() const override { return "py_driver.tpl"; }
    
    std::string gen_read_input(const MethodInfo& info) override;
    std::string gen_args(const MethodInfo& info) override;
};

}