#include <cstdlib>
#include <iostream>

#include "services/easy_judger.h"

using nexus_gate::EasyJudger;
using nlohmann::json;

namespace {

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

template <typename Fn>
void expect_throw(Fn&& fn, const char* message) {
    try {
        fn();
    } catch (...) {
        return;
    }
    std::cerr << "FAIL: " << message << std::endl;
    std::exit(1);
}

}  // namespace

int main() {
    EasyJudger judger;

    const auto tf = judger.judge(json{
        {"question_id", "q_tf"},
        {"question_type", "true_false"},
        {"answer", true},
        {"standard_answer", "true"},
    });
    expect(tf.accepted, "true_false should be accepted");

    const auto single = judger.judge(json{
        {"question_id", "q_single"},
        {"question_type", "single_choice"},
        {"answer", "b"},
        {"standard_answer", "B"},
    });
    expect(single.accepted, "single_choice should ignore case");

    const auto multi = judger.judge(json{
        {"question_id", "q_multi"},
        {"question_type", "multiple_choice"},
        {"answer", json::array({"C", "A", "A"})},
        {"standard_answer", "AC"},
    });
    expect(multi.accepted, "multiple_choice should deduplicate and ignore order");

    const auto wrong = judger.judge(json{
        {"question_id", "q_wrong"},
        {"question_type", "single_choice"},
        {"answer", "A"},
        {"standard_answer", "C"},
    });
    expect(!wrong.accepted, "wrong answer should be rejected");
    expect(wrong.status == "wrong_answer", "wrong answer status should be wrong_answer");

    const auto constrained_single = judger.judge(json{
        {"question_id", "q_single_meta"},
        {"question_type", "single_choice"},
        {"answer", "B"},
        {"standard_answer", "B"},
        {"metadata", {{"options", json::array({"A", "B", "C"})}, {"full_score", 2.0}}},
    });
    expect(constrained_single.accepted, "single_choice should accept valid metadata constrained option");
    expect(constrained_single.score == 2.0, "single_choice should use metadata full_score");

    const auto partial_multi = judger.judge(json{
        {"question_id", "q_multi_partial"},
        {"question_type", "multiple_choice"},
        {"answer", json::array({"A"})},
        {"standard_answer", json::array({"A", "C"})},
        {"metadata",
         {{"options", json::array({"A", "B", "C", "D"})},
          {"min_selections", 1},
          {"max_selections", 2},
          {"allow_partial_credit", true},
          {"full_score", 4.0}}},
    });
    expect(!partial_multi.accepted, "partial multi should not be fully accepted");
    expect(partial_multi.status == "partially_correct", "partial multi should report partially_correct");
    expect(partial_multi.score == 2.0, "partial multi should award partial credit");

    expect_throw(
        [&] {
            judger.judge(json{
                {"question_id", "q_invalid_option"},
                {"question_type", "single_choice"},
                {"answer", "D"},
                {"standard_answer", "B"},
                {"metadata", {{"options", json::array({"A", "B", "C"})}}},
            });
        },
        "single_choice should reject answer outside metadata options");

    expect_throw(
        [&] {
            judger.judge(json{
                {"question_id", "q_invalid_bounds"},
                {"question_type", "multiple_choice"},
                {"answer", json::array({"A"})},
                {"standard_answer", json::array({"A", "B"})},
                {"metadata", {{"min_selections", 3}, {"max_selections", 2}}},
            });
        },
        "multiple_choice should reject invalid selection bounds");

    std::cout << "easy_judger tests passed" << std::endl;
    return 0;
}
