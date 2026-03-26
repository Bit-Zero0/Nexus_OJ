#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "services/problem_service.h"

using nlohmann::json;

namespace {

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

}  // namespace

int main() {
    nexus_gate::ProblemConfig config;
    config.storage_dir = (std::filesystem::temp_directory_path() / "nexusgate_problem_test").string();
    std::filesystem::remove_all(config.storage_dir);

    nexus_gate::EasyJudger easy_judger;
    nexus_gate::ProblemService service(config, easy_judger);

    auto acm_problem = service.create_problem(json{
        {"problem_id", "p-acm-1"},
        {"title", "Two Sum"},
        {"description", "acm sample"},
        {"judge_mode", "acm"},
        {"languages", json::array({"cpp"})},
        {"testcases", json::array({{{"input", "1 2\n"}, {"output", "3\n"}}})},
    });
    expect(acm_problem.at("problem_id") == "p-acm-1", "acm problem should be created");

    auto easy_problem = service.validate_problem(json{
        {"title", "True False Demo"},
        {"description", "easy problem"},
        {"judge_mode", "easy"},
        {"easy_judger",
         {{"question_type", "true_false"}, {"standard_answer", true}, {"metadata", json::object()}}},
    });
    expect(easy_problem.at("ok").get<bool>(), "easy problem validation should pass");

    auto updated = service.update_testcases("p-acm-1", json{
        {"testcases", json::array({{{"input", "2 3\n"}, {"output", "5\n"}}})},
    });
    expect(updated.at("testcases").size() == 1, "testcases should be replaced");
    expect(updated.at("testcases")[0].at("output") == "5\n", "updated testcase output should persist");

    std::cout << "problem_service tests passed" << std::endl;
    return 0;
}
