#pragma once

#include <string>
#include <vector>

#include "utils/json.hpp"

namespace nexus_gate {

struct EasyJudgeResult {
    std::string submission_id;
    std::string question_id;
    std::string question_type;
    std::string status;
    bool accepted = false;
    double score = 0.0;
    double max_score = 1.0;
    nlohmann::json normalized_answer;
    nlohmann::json normalized_standard_answer;
    nlohmann::json metadata;
};

class EasyJudger {
public:
    EasyJudgeResult judge(const nlohmann::json& request) const;

    nlohmann::json build_http_response(const EasyJudgeResult& result) const;
    nlohmann::json build_submission_update(const EasyJudgeResult& result) const;

private:
    std::string ensure_string(const nlohmann::json& request, const char* key) const;
    nlohmann::json get_metadata(const nlohmann::json& request) const;
    bool get_bool_or_default(const nlohmann::json& obj, const char* key, bool default_value) const;
    double get_number_or_default(const nlohmann::json& obj, const char* key, double default_value) const;
    size_t get_size_or_default(const nlohmann::json& obj, const char* key, size_t default_value) const;
    std::vector<std::string> normalize_declared_options(const nlohmann::json& metadata) const;
    void validate_options_subset(const std::vector<std::string>& values,
                                 const std::vector<std::string>& declared_options,
                                 const char* field_name) const;
    void validate_selection_bounds(size_t selection_count,
                                   const nlohmann::json& metadata,
                                   const char* field_name) const;
    std::string normalize_true_false(const nlohmann::json& value) const;
    std::string normalize_single_choice(const nlohmann::json& value) const;
    std::vector<std::string> normalize_multiple_choice(const nlohmann::json& value) const;
};

}  // namespace nexus_gate
