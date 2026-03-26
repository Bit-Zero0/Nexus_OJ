#pragma once
#include <string>
#include <vector>

namespace oj {

struct MethodInfo {
    std::string name;
    std::string return_type;
    struct Param {
        std::string name;
        std::string type;
    };
    std::vector<Param> params;
};

}