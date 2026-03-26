#include "services/easy_judger.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>

#include "common/judge_task_codec.h"

namespace nexus_gate {

namespace {

std::string trim(std::string value) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string to_upper(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return value;
}

}  // namespace

std::string EasyJudger::ensure_string(const nlohmann::json& request, const char* key) const {
    if (!request.contains(key) || !request.at(key).is_string()) {
        throw std::runtime_error(std::string(key) + " must be a string");
    }
    const auto value = trim(request.at(key).get<std::string>());
    if (value.empty()) {
        throw std::runtime_error(std::string(key) + " must not be empty");
    }
    return value;
}

nlohmann::json EasyJudger::get_metadata(const nlohmann::json& request) const {
    if (!request.contains("metadata") || request.at("metadata").is_null()) {
        return nlohmann::json::object();
    }
    if (!request.at("metadata").is_object()) {
        throw std::runtime_error("metadata must be an object");
    }
    return request.at("metadata");
}

bool EasyJudger::get_bool_or_default(const nlohmann::json& obj, const char* key, bool default_value) const {
    if (!obj.contains(key)) {
        return default_value;
    }
    if (!obj.at(key).is_boolean()) {
        throw std::runtime_error(std::string(key) + " must be a boolean");
    }
    return obj.at(key).get<bool>();
}

double EasyJudger::get_number_or_default(const nlohmann::json& obj, const char* key, double default_value) const {
    if (!obj.contains(key)) {
        return default_value;
    }
    if (!obj.at(key).is_number()) {
        throw std::runtime_error(std::string(key) + " must be a number");
    }
    const auto value = obj.at(key).get<double>();
    if (value < 0.0) {
        throw std::runtime_error(std::string(key) + " must be non-negative");
    }
    return value;
}

size_t EasyJudger::get_size_or_default(const nlohmann::json& obj, const char* key, size_t default_value) const {
    if (!obj.contains(key)) {
        return default_value;
    }
    if (!obj.at(key).is_number_integer()) {
        throw std::runtime_error(std::string(key) + " must be a non-negative integer");
    }
    const auto value = obj.at(key).get<long long>();
    if (value < 0) {
        throw std::runtime_error(std::string(key) + " must be a non-negative integer");
    }
    return static_cast<size_t>(value);
}

std::vector<std::string> EasyJudger::normalize_declared_options(const nlohmann::json& metadata) const {
    if (!metadata.contains("options")) {
        return {};
    }
    if (!metadata.at("options").is_array() || metadata.at("options").empty()) {
        throw std::runtime_error("metadata.options must be a non-empty array");
    }

    std::vector<std::string> options;
    for (const auto& item : metadata.at("options")) {
        if (!item.is_string()) {
            throw std::runtime_error("metadata.options must contain only strings");
        }
        const auto option = to_upper(trim(item.get<std::string>()));
        if (option.empty()) {
            throw std::runtime_error("metadata.options must not contain empty strings");
        }
        options.push_back(option);
    }

    std::sort(options.begin(), options.end());
    options.erase(std::unique(options.begin(), options.end()), options.end());
    return options;
}

void EasyJudger::validate_options_subset(const std::vector<std::string>& values,
                                         const std::vector<std::string>& declared_options,
                                         const char* field_name) const {
    if (declared_options.empty()) {
        return;
    }

    for (const auto& value : values) {
        if (!std::binary_search(declared_options.begin(), declared_options.end(), value)) {
            throw std::runtime_error(std::string(field_name) + " contains option outside metadata.options");
        }
    }
}

void EasyJudger::validate_selection_bounds(size_t selection_count,
                                           const nlohmann::json& metadata,
                                           const char* field_name) const {
    const auto min_selections = get_size_or_default(metadata, "min_selections", 0);
    const auto max_selections = get_size_or_default(metadata, "max_selections", 0);

    if (max_selections != 0 && min_selections > max_selections) {
        throw std::runtime_error("min_selections must be <= max_selections");
    }
    if (selection_count < min_selections) {
        throw std::runtime_error(std::string(field_name) + " violates min_selections");
    }
    if (max_selections != 0 && selection_count > max_selections) {
        throw std::runtime_error(std::string(field_name) + " violates max_selections");
    }
}

std::string EasyJudger::normalize_true_false(const nlohmann::json& value) const {
    if (value.is_boolean()) {
        return value.get<bool>() ? "TRUE" : "FALSE";
    }
    if (!value.is_string()) {
        throw std::runtime_error("true_false answer must be bool or string");
    }

    const auto normalized = to_upper(trim(value.get<std::string>()));
    if (normalized == "TRUE" || normalized == "T" || normalized == "1" || normalized == "YES" ||
        normalized == "Y" || normalized == "对") {
        return "TRUE";
    }
    if (normalized == "FALSE" || normalized == "F" || normalized == "0" || normalized == "NO" ||
        normalized == "N" || normalized == "错") {
        return "FALSE";
    }

    throw std::runtime_error("invalid true_false answer");
}

std::string EasyJudger::normalize_single_choice(const nlohmann::json& value) const {
    if (value.is_array()) {
        if (value.size() != 1 || !value[0].is_string()) {
            throw std::runtime_error("single_choice answer must contain exactly one option");
        }
        return normalize_single_choice(value[0]);
    }

    if (!value.is_string()) {
        throw std::runtime_error("single_choice answer must be a string");
    }

    const auto normalized = to_upper(trim(value.get<std::string>()));
    if (normalized.empty()) {
        throw std::runtime_error("single_choice answer must not be empty");
    }
    return normalized;
}

std::vector<std::string> EasyJudger::normalize_multiple_choice(const nlohmann::json& value) const {
    std::vector<std::string> options;
    if (value.is_string()) {
        const auto normalized = to_upper(trim(value.get<std::string>()));
        for (char ch : normalized) {
            if (!std::isspace(static_cast<unsigned char>(ch))) {
                options.emplace_back(1, ch);
            }
        }
    } else if (value.is_array()) {
        for (const auto& item : value) {
            if (!item.is_string()) {
                throw std::runtime_error("multiple_choice answer array must contain only strings");
            }
            const auto option = to_upper(trim(item.get<std::string>()));
            if (!option.empty()) {
                options.push_back(option);
            }
        }
    } else {
        throw std::runtime_error("multiple_choice answer must be string or array");
    }

    if (options.empty()) {
        throw std::runtime_error("multiple_choice answer must not be empty");
    }

    std::sort(options.begin(), options.end());
    options.erase(std::unique(options.begin(), options.end()), options.end());
    return options;
}

EasyJudgeResult EasyJudger::judge(const nlohmann::json& request) const {
    EasyJudgeResult result;
    result.submission_id = request.contains("submission_id") && request.at("submission_id").is_string() &&
                                   !trim(request.at("submission_id").get<std::string>()).empty()
                               ? trim(request.at("submission_id").get<std::string>())
                               : generate_submission_id();
    result.question_id = ensure_string(request, "question_id");
    result.question_type = ensure_string(request, "question_type");
    result.metadata = get_metadata(request);
    result.max_score = get_number_or_default(result.metadata, "full_score", 1.0);

    if (!request.contains("answer")) {
        throw std::runtime_error("answer is required");
    }
    if (!request.contains("standard_answer")) {
        throw std::runtime_error("standard_answer is required");
    }

    const auto question_type = to_upper(result.question_type);
    if (question_type == "TRUE_FALSE" || question_type == "JUDGE") {
        if (result.metadata.contains("options") || result.metadata.contains("min_selections") ||
            result.metadata.contains("max_selections") || result.metadata.contains("allow_partial_credit")) {
            throw std::runtime_error("true_false does not support choice metadata");
        }
        const auto user = normalize_true_false(request.at("answer"));
        const auto standard = normalize_true_false(request.at("standard_answer"));
        result.normalized_answer = user;
        result.normalized_standard_answer = standard;
        result.accepted = user == standard;
        result.score = result.accepted ? result.max_score : 0.0;
    } else if (question_type == "SINGLE_CHOICE") {
        const auto declared_options = normalize_declared_options(result.metadata);
        const auto user = normalize_single_choice(request.at("answer"));
        const auto standard = normalize_single_choice(request.at("standard_answer"));
        validate_options_subset({user}, declared_options, "answer");
        validate_options_subset({standard}, declared_options, "standard_answer");
        validate_selection_bounds(1, result.metadata, "answer");
        validate_selection_bounds(1, result.metadata, "standard_answer");
        result.normalized_answer = user;
        result.normalized_standard_answer = standard;
        result.accepted = user == standard;
        result.score = result.accepted ? result.max_score : 0.0;
    } else if (question_type == "MULTIPLE_CHOICE") {
        const auto declared_options = normalize_declared_options(result.metadata);
        const auto user = normalize_multiple_choice(request.at("answer"));
        const auto standard = normalize_multiple_choice(request.at("standard_answer"));
        validate_options_subset(user, declared_options, "answer");
        validate_options_subset(standard, declared_options, "standard_answer");
        validate_selection_bounds(user.size(), result.metadata, "answer");
        validate_selection_bounds(standard.size(), result.metadata, "standard_answer");
        result.normalized_answer = user;
        result.normalized_standard_answer = standard;
        result.accepted = user == standard;
        if (result.accepted) {
            result.score = result.max_score;
        } else if (get_bool_or_default(result.metadata, "allow_partial_credit", false)) {
            size_t correct_count = 0;
            bool has_wrong_option = false;
            for (const auto& option : user) {
                if (std::binary_search(standard.begin(), standard.end(), option)) {
                    ++correct_count;
                } else {
                    has_wrong_option = true;
                }
            }

            if (!has_wrong_option && !standard.empty()) {
                result.score = result.max_score *
                               (static_cast<double>(correct_count) / static_cast<double>(standard.size()));
                if (result.score > 0.0) {
                    result.status = "partially_correct";
                }
            } else {
                result.score = 0.0;
            }
        } else {
            result.score = 0.0;
        }
    } else {
        throw std::runtime_error("unsupported question_type");
    }

    if (result.accepted) {
        result.status = "accepted";
    } else if (result.status.empty()) {
        result.status = "wrong_answer";
    }
    return result;
}

nlohmann::json EasyJudger::build_http_response(const EasyJudgeResult& result) const {
    return {
        {"ok", true},
        {"source", "easy_judger"},
        {"submission_id", result.submission_id},
        {"question_id", result.question_id},
        {"result",
         {{"question_type", result.question_type},
          {"status", result.status},
          {"accepted", result.accepted},
          {"score", result.score},
          {"max_score", result.max_score},
          {"answer", result.normalized_answer},
          {"standard_answer", result.normalized_standard_answer},
          {"metadata", result.metadata}}}};
}

nlohmann::json EasyJudger::build_submission_update(const EasyJudgeResult& result) const {
    return {
        {"submission_id", result.submission_id},
        {"question_id", result.question_id},
        {"source", "easy_judger"},
        {"status", result.status},
        {"accepted", result.accepted},
        {"score", result.score},
        {"max_score", result.max_score},
        {"question_type", result.question_type},
        {"answer", result.normalized_answer},
        {"standard_answer", result.normalized_standard_answer},
        {"metadata", result.metadata}};
}

}  // namespace nexus_gate
