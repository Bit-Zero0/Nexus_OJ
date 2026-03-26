#include "services/problem_service.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace nexus_gate {

namespace {

using json = nlohmann::json;

long long now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string trim(std::string value) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

long long to_positive_integer(const json& value, const char* field_name) {
    if (!value.is_number_integer()) {
        throw std::runtime_error(std::string(field_name) + " must be an integer");
    }
    const auto number = value.get<long long>();
    if (number <= 0) {
        throw std::runtime_error(std::string(field_name) + " must be positive");
    }
    return number;
}

std::string to_lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

json parse_json_string_or_value(const json& value, const char* field_name) {
    if (value.is_object() || value.is_array()) {
        return value;
    }
    if (value.is_string()) {
        try {
            return json::parse(value.get<std::string>());
        } catch (const std::exception& ex) {
            throw std::runtime_error(std::string(field_name) + " must be valid JSON: " + ex.what());
        }
    }
    throw std::runtime_error(std::string(field_name) + " must be JSON object/array or JSON string");
}

int find_column(PGresult* result, const char* column_name) {
    const int column = PQfnumber(result, column_name);
    if (column < 0) {
        throw std::runtime_error(std::string("column not found: ") + column_name);
    }
    return column;
}

std::string get_value(PGresult* result, int row, const char* column_name) {
    const int column = find_column(result, column_name);
    if (PQgetisnull(result, row, column) != 0) {
        return {};
    }
    return PQgetvalue(result, row, column);
}

}  // namespace

ProblemService::ProblemService(const ProblemConfig& config,
                               const EasyJudger& easy_judger,
                               PostgresClient* postgres)
    : config_(config), easy_judger_(easy_judger), postgres_(postgres) {
    std::filesystem::create_directories(config_.storage_dir);
    ensure_schema();
    seed_database_if_empty();
}

bool ProblemService::postgres_enabled() const {
    return postgres_ != nullptr && postgres_->enabled();
}

void ProblemService::ensure_schema() {
    if (!postgres_enabled()) {
        return;
    }

    postgres_->exec(
        "CREATE TABLE IF NOT EXISTS problems ("
        "problem_code VARCHAR(128) PRIMARY KEY,"
        "title TEXT NOT NULL,"
        "description TEXT NOT NULL DEFAULT '',"
        "judge_mode VARCHAR(32) NOT NULL,"
        "judge_queue VARCHAR(32) NOT NULL DEFAULT '',"
        "judge_method VARCHAR(32) NOT NULL DEFAULT 'normal',"
        "languages_json JSONB NOT NULL DEFAULT '[]'::jsonb,"
        "tags_json JSONB NOT NULL DEFAULT '[]'::jsonb,"
        "resource_limits_json JSONB NOT NULL DEFAULT '{}'::jsonb,"
        "judge_config_json JSONB NOT NULL DEFAULT '{}'::jsonb,"
        "easy_judger_json JSONB NOT NULL DEFAULT '{}'::jsonb,"
        "function_details_json JSONB,"
        "spj_source_code TEXT,"
        "spj_language VARCHAR(32),"
        "created_at_ms BIGINT NOT NULL,"
        "updated_at_ms BIGINT NOT NULL"
        ")");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS judge_queue VARCHAR(32) NOT NULL DEFAULT ''");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS judge_method VARCHAR(32) NOT NULL DEFAULT 'normal'");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS resource_limits_json JSONB NOT NULL DEFAULT '{}'::jsonb");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS judge_config_json JSONB NOT NULL DEFAULT '{}'::jsonb");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS spj_source_code TEXT");
    postgres_->exec("ALTER TABLE problems ADD COLUMN IF NOT EXISTS spj_language VARCHAR(32)");
    postgres_->exec(
        "CREATE TABLE IF NOT EXISTS problem_testcases ("
        "problem_code VARCHAR(128) NOT NULL REFERENCES problems(problem_code) ON DELETE CASCADE,"
        "case_no INTEGER NOT NULL,"
        "input_data TEXT NOT NULL DEFAULT '',"
        "output_data TEXT NOT NULL DEFAULT '',"
        "raw_json JSONB NOT NULL DEFAULT '{}'::jsonb,"
        "PRIMARY KEY(problem_code, case_no)"
        ")");
}

void ProblemService::seed_database_if_empty() {
    if (!postgres_enabled()) {
        return;
    }

    const auto count_result = postgres_->exec("SELECT COUNT(*) AS count FROM problems");
    if (std::stoll(get_value(count_result.get(), 0, "count")) > 0) {
        return;
    }

    bool imported = false;
    for (const auto& entry : std::filesystem::directory_iterator(config_.storage_dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") {
            continue;
        }
        std::ifstream in(entry.path());
        if (!in.is_open()) {
            continue;
        }
        json problem;
        in >> problem;
        save_problem_db(problem);
        imported = true;
    }

    if (!imported) {
        save_problem_db(json{
            {"problem_id", "sample-two-sum"},
            {"title", "两数之和"},
            {"description", "给定整数数组 nums 和目标值 target，返回和为 target 的两个数字。"},
            {"judge_mode", "acm"},
            {"languages", json::array({"cpp", "python"})},
            {"tags", json::array({"数组", "哈希表"})},
            {"resource_limits",
             {{"cpp", {{"time_limit_ms", 1000}, {"memory_limit_kb", 51200}}},
              {"python", {{"time_limit_ms", 2000}, {"memory_limit_kb", 102400}}}}},
            {"testcases", json::array({{{"input", "4\n2 7 11 15\n9\n"}, {"output", "0 1\n"}}})},
            {"created_at_ms", now_ms()},
            {"updated_at_ms", now_ms()},
        });

        save_problem_db(json{
            {"problem_id", "sample-true-false"},
            {"title", "TCP 三次握手判断题"},
            {"description", "TCP 建立连接时是否需要三次握手？"},
            {"judge_mode", "easy"},
            {"languages", json::array()},
            {"tags", json::array({"网络", "EasyJudger"})},
            {"testcases", json::array()},
            {"easy_judger",
             {{"question_type", "true_false"}, {"standard_answer", "TRUE"}, {"metadata", json::object()}}},
            {"created_at_ms", now_ms()},
            {"updated_at_ms", now_ms()},
        });
    }
}

std::string ProblemService::ensure_string(const json& request, const char* key) const {
    if (!request.contains(key) || !request.at(key).is_string()) {
        throw std::runtime_error(std::string(key) + " must be a string");
    }
    const auto value = trim(request.at(key).get<std::string>());
    if (value.empty()) {
        throw std::runtime_error(std::string(key) + " must not be empty");
    }
    return value;
}

std::string ProblemService::slugify(const std::string& value) const {
    std::string out;
    out.reserve(value.size());
    for (char ch : value) {
        if (std::isalnum(static_cast<unsigned char>(ch))) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        } else if (ch == ' ' || ch == '-' || ch == '_') {
            if (out.empty() || out.back() == '-') {
                continue;
            }
            out.push_back('-');
        }
    }
    if (out.empty()) {
        out = "problem";
    }
    return out;
}

std::string ProblemService::generate_problem_id() const {
    static unsigned long long counter = 1;
    std::ostringstream oss;
    oss << "problem-" << now_ms() << "-" << counter++;
    return oss.str();
}

std::string ProblemService::ensure_problem_id(const json& request) const {
    if (request.contains("problem_id") && request.at("problem_id").is_string()) {
        const auto value = trim(request.at("problem_id").get<std::string>());
        if (!value.empty()) {
            static const std::regex pattern(R"(^[A-Za-z0-9._-]+$)");
            if (!std::regex_match(value, pattern)) {
                throw std::runtime_error("problem_id contains invalid characters");
            }
            return value;
        }
    }

    if (request.contains("title") && request.at("title").is_string()) {
        return slugify(request.at("title").get<std::string>());
    }

    return generate_problem_id();
}

std::string ProblemService::ensure_mode(const json& request) const {
    const auto mode = to_lower(ensure_string(request, "judge_mode"));
    if (mode != "acm" && mode != "functional" && mode != "easy") {
        throw std::runtime_error("judge_mode must be acm, functional, or easy");
    }
    return mode;
}

std::filesystem::path ProblemService::problem_path(const std::string& problem_id) const {
    return std::filesystem::path(config_.storage_dir) / (problem_id + ".json");
}

json ProblemService::load_problem(const std::string& problem_id) const {
    if (postgres_enabled()) {
        return load_problem_db(problem_id);
    }

    const auto path = problem_path(problem_id);
    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("problem not found");
    }
    std::ifstream in(path);
    json problem;
    in >> problem;
    return problem;
}

bool ProblemService::problem_exists(const std::string& problem_id) const {
    try {
        (void)load_problem(problem_id);
        return true;
    } catch (...) {
        return false;
    }
}

void ProblemService::delete_problem(const std::string& problem_id) const {
    if (postgres_enabled()) {
        postgres_->exec_params("DELETE FROM problems WHERE problem_code = $1", {problem_id});
        return;
    }
    const auto path = problem_path(problem_id);
    if (std::filesystem::exists(path)) {
        std::filesystem::remove(path);
    }
}

json ProblemService::save_problem(const json& problem) const {
    if (postgres_enabled()) {
        return save_problem_db(problem);
    }

    const auto path = problem_path(problem.at("problem_id").get<std::string>());
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path);
    out << problem.dump(2);
    return problem;
}

json ProblemService::save_problem_db(const json& problem) const {
    postgres_->exec_params(
        "INSERT INTO problems (problem_code, title, description, judge_mode, judge_queue, judge_method, "
        "languages_json, tags_json, resource_limits_json, judge_config_json, easy_judger_json, function_details_json, spj_source_code, "
        "spj_language, created_at_ms, updated_at_ms) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8::jsonb, $9::jsonb, $10::jsonb, $11::jsonb, $12::jsonb, $13, $14, $15::bigint, $16::bigint) "
        "ON CONFLICT (problem_code) DO UPDATE SET title = EXCLUDED.title, description = EXCLUDED.description, "
        "judge_mode = EXCLUDED.judge_mode, judge_queue = EXCLUDED.judge_queue, judge_method = EXCLUDED.judge_method, "
        "languages_json = EXCLUDED.languages_json, tags_json = EXCLUDED.tags_json, "
        "resource_limits_json = EXCLUDED.resource_limits_json, judge_config_json = EXCLUDED.judge_config_json, easy_judger_json = EXCLUDED.easy_judger_json, "
        "function_details_json = EXCLUDED.function_details_json, spj_source_code = EXCLUDED.spj_source_code, "
        "spj_language = EXCLUDED.spj_language, "
        "updated_at_ms = EXCLUDED.updated_at_ms",
        {problem.at("problem_id").get<std::string>(),
         problem.value("title", ""),
         problem.value("description", ""),
         problem.value("judge_mode", ""),
         problem.value("judge_queue", ""),
         problem.value("judge_method", "normal"),
         problem.value("languages", json::array()).dump(),
         problem.value("tags", json::array()).dump(),
         problem.value("resource_limits", json::object()).dump(),
         problem.value("judge_config", json::object()).dump(),
         problem.value("easy_judger", json::object()).dump(),
         problem.contains("function_details_json") ? std::optional(problem.at("function_details_json").dump())
                                                   : std::optional<std::string>(std::string("null")),
         problem.contains("spj_source_code") ? std::optional(problem.at("spj_source_code").get<std::string>())
                                             : std::optional<std::string>(std::string()),
         problem.contains("spj_language") ? std::optional(problem.at("spj_language").get<std::string>())
                                          : std::optional<std::string>(std::string()),
         std::to_string(problem.value("created_at_ms", now_ms())),
         std::to_string(problem.value("updated_at_ms", now_ms()))});

    postgres_->exec_params("DELETE FROM problem_testcases WHERE problem_code = $1",
                           {problem.at("problem_id").get<std::string>()});

    int case_no = 1;
    for (const auto& testcase : problem.value("testcases", json::array())) {
        postgres_->exec_params(
            "INSERT INTO problem_testcases (problem_code, case_no, input_data, output_data, raw_json) "
            "VALUES ($1, $2::int, $3, $4, $5::jsonb)",
            {problem.at("problem_id").get<std::string>(),
             std::to_string(case_no++),
             testcase.value("input", ""),
             testcase.value("output", ""),
             testcase.dump()});
    }
    return load_problem_db(problem.at("problem_id").get<std::string>());
}

json ProblemService::load_problem_db(const std::string& problem_id) const {
    auto result = postgres_->exec_params(
        "SELECT problem_code, title, description, judge_mode, judge_queue, judge_method, languages_json, tags_json, "
        "resource_limits_json, judge_config_json, easy_judger_json, function_details_json, spj_source_code, spj_language, created_at_ms, updated_at_ms "
        "FROM problems WHERE problem_code = $1",
        {problem_id});
    if (PQntuples(result.get()) == 0) {
        throw std::runtime_error("problem not found");
    }

    json problem;
    problem["problem_id"] = get_value(result.get(), 0, "problem_code");
    problem["title"] = get_value(result.get(), 0, "title");
    problem["description"] = get_value(result.get(), 0, "description");
    problem["judge_mode"] = get_value(result.get(), 0, "judge_mode");
    problem["judge_queue"] = get_value(result.get(), 0, "judge_queue");
    problem["judge_method"] = get_value(result.get(), 0, "judge_method");
    problem["languages"] = json::parse(get_value(result.get(), 0, "languages_json"));
    problem["tags"] = json::parse(get_value(result.get(), 0, "tags_json"));
    problem["resource_limits"] = json::parse(get_value(result.get(), 0, "resource_limits_json"));
    problem["judge_config"] = json::parse(get_value(result.get(), 0, "judge_config_json"));
    problem["easy_judger"] = json::parse(get_value(result.get(), 0, "easy_judger_json"));
    const auto function_details_raw = get_value(result.get(), 0, "function_details_json");
    if (!function_details_raw.empty()) {
        auto parsed_function_details = json::parse(function_details_raw);
        if (!parsed_function_details.is_null()) {
            problem["function_details_json"] = normalize_function_details(std::move(parsed_function_details));
        }
    }
    if (!get_value(result.get(), 0, "spj_source_code").empty()) {
        problem["spj_source_code"] = get_value(result.get(), 0, "spj_source_code");
    }
    if (!get_value(result.get(), 0, "spj_language").empty()) {
        problem["spj_language"] = get_value(result.get(), 0, "spj_language");
    }
    problem["created_at_ms"] = std::stoll(get_value(result.get(), 0, "created_at_ms"));
    problem["updated_at_ms"] = std::stoll(get_value(result.get(), 0, "updated_at_ms"));

    auto testcase_result = postgres_->exec_params(
        "SELECT raw_json FROM problem_testcases WHERE problem_code = $1 ORDER BY case_no ASC",
        {problem_id});
    json testcases = json::array();
    for (int i = 0; i < PQntuples(testcase_result.get()); ++i) {
        testcases.push_back(json::parse(get_value(testcase_result.get(), i, "raw_json")));
    }
    problem["testcases"] = std::move(testcases);
    return problem;
}

json ProblemService::validate_testcases(const std::string& judge_mode, const json& request) const {
    if (!request.contains("testcases")) {
        throw std::runtime_error("testcases is required");
    }

    const auto testcases = parse_json_string_or_value(request.at("testcases"), "testcases");
    if (!testcases.is_array()) {
        throw std::runtime_error("testcases must be an array");
    }
    if (judge_mode != "easy" && testcases.empty()) {
        throw std::runtime_error("testcases must not be empty");
    }

    for (const auto& testcase : testcases) {
        if (!testcase.is_object()) {
            throw std::runtime_error("each testcase must be an object");
        }
        if (judge_mode == "acm" || judge_mode == "functional") {
            if (!testcase.contains("input") || !testcase.contains("output") ||
                !testcase.at("input").is_string() || !testcase.at("output").is_string()) {
                throw std::runtime_error("acm/functional testcase requires string input and output");
            }
        }
    }
    return testcases;
}

json ProblemService::validate_easy_problem(const json& request) const {
    if (!request.contains("easy_judger") || !request.at("easy_judger").is_object()) {
        throw std::runtime_error("easy_judger object is required for easy mode");
    }

    auto easy_problem = request.at("easy_judger");
    if (!easy_problem.contains("question_type")) {
        throw std::runtime_error("easy_judger.question_type is required");
    }
    if (!easy_problem.contains("standard_answer")) {
        throw std::runtime_error("easy_judger.standard_answer is required");
    }

    json validation_request{
        {"question_id", "validate-only"},
        {"question_type", easy_problem.at("question_type")},
        {"answer", easy_problem.at("standard_answer")},
        {"standard_answer", easy_problem.at("standard_answer")}};
    if (easy_problem.contains("metadata")) {
        validation_request["metadata"] = easy_problem.at("metadata");
    }

    auto validation = easy_judger_.judge(validation_request);
    return json{
        {"question_type", easy_problem.at("question_type")},
        {"standard_answer", validation.normalized_standard_answer},
        {"metadata", easy_problem.value("metadata", json::object())}};
}

json ProblemService::normalize_function_details(const json& value) const {
    auto details = parse_json_string_or_value(value, "function_details_json");
    if (!details.is_object()) {
        throw std::runtime_error("function_details_json must be an object");
    }

    if (!details.contains("function_name") || !details.at("function_name").is_string() ||
        trim(details.at("function_name").get<std::string>()).empty()) {
        throw std::runtime_error("function_details_json.function_name is required");
    }

    if (!details.contains("return_type") || !details.at("return_type").is_string() ||
        trim(details.at("return_type").get<std::string>()).empty()) {
        throw std::runtime_error("function_details_json.return_type is required");
    }

    json params = json::array();
    if (details.contains("params")) {
        params = details.at("params");
    } else if (details.contains("arguments")) {
        params = details.at("arguments");
    }

    if (!params.is_array()) {
        throw std::runtime_error("function_details_json.params must be an array");
    }

    for (const auto& param : params) {
        if (!param.is_object()) {
            throw std::runtime_error("each function parameter must be an object");
        }
        if (!param.contains("name") || !param.at("name").is_string() ||
            trim(param.at("name").get<std::string>()).empty()) {
            throw std::runtime_error("each function parameter requires non-empty name");
        }
        if (!param.contains("type") || !param.at("type").is_string() ||
            trim(param.at("type").get<std::string>()).empty()) {
            throw std::runtime_error("each function parameter requires non-empty type");
        }
    }

    details["params"] = params;
    details.erase("arguments");
    return details;
}

json ProblemService::normalize_judge_config(const json& value) const {
    auto config = parse_json_string_or_value(value, "judge_config");
    if (!config.is_object()) {
        throw std::runtime_error("judge_config must be an object");
    }

    json normalized = json::object();
    normalized["ignore_whitespace"] = config.value("ignore_whitespace", true);
    normalized["ignore_case"] = config.value("ignore_case", false);
    normalized["is_unordered"] = config.value("is_unordered", false);
    normalized["is_token_mode"] = config.value("is_token_mode", false);
    normalized["is_float"] = config.value("is_float", false);
    normalized["float_epsilon"] = config.value("float_epsilon", 0.0);
    return normalized;
}

json ProblemService::normalize_resource_limits(const json& request,
                                               const json& languages) const {
    json normalized = json::object();
    json incoming = json::object();
    if (request.contains("resource_limits")) {
        incoming = parse_json_string_or_value(request.at("resource_limits"), "resource_limits");
        if (!incoming.is_object()) {
            throw std::runtime_error("resource_limits must be an object");
        }
    }

    for (const auto& language_value : languages) {
        if (!language_value.is_string()) {
            continue;
        }
        const auto language = trim(language_value.get<std::string>());
        if (language.empty()) {
            continue;
        }

        long long time_limit_ms = 1000;
        long long memory_limit_kb = 51200;
        if (language == "python") {
            time_limit_ms = 2000;
            memory_limit_kb = 102400;
        }

        if (incoming.contains(language)) {
            const auto& limit = incoming.at(language);
            if (!limit.is_object()) {
                throw std::runtime_error("resource_limits.<language> must be an object");
            }
            if (limit.contains("time_limit_ms")) {
                time_limit_ms = to_positive_integer(limit.at("time_limit_ms"), "time_limit_ms");
            }
            if (limit.contains("memory_limit_kb")) {
                memory_limit_kb = to_positive_integer(limit.at("memory_limit_kb"), "memory_limit_kb");
            }
        }

        normalized[language] = {{"time_limit_ms", time_limit_ms}, {"memory_limit_kb", memory_limit_kb}};
    }

    return normalized;
}

json ProblemService::normalize_problem(const std::string* forced_problem_id,
                                       const json& request,
                                       bool require_existing) const {
    json normalized = json::object();
    const auto original_problem_id = forced_problem_id != nullptr ? *forced_problem_id : std::string();
    const auto problem_id =
        require_existing ? ensure_problem_id(request) : ensure_problem_id(request);
    if (require_existing) {
        load_problem(original_problem_id);
    }

    normalized["problem_id"] = problem_id;
    normalized["title"] = ensure_string(request, "title");
    normalized["description"] = request.value("description", "");
    normalized["judge_mode"] = ensure_mode(request);
    normalized["judge_queue"] = normalized.at("judge_mode") == "easy" ? "" : request.value("judge_queue", "");
    normalized["judge_method"] = to_lower(request.value("judge_method", "normal"));
    normalized["languages"] = request.value("languages", json::array({"cpp", "python"}));
    normalized["resource_limits"] = normalize_resource_limits(request, normalized["languages"]);
    normalized["updated_at_ms"] = now_ms();

    if (request.contains("tags")) {
        normalized["tags"] = request.at("tags");
    } else {
        normalized["tags"] = json::array();
    }

    const auto judge_mode = normalized.at("judge_mode").get<std::string>();
    if (judge_mode == "acm" || judge_mode == "functional") {
        normalized["testcases"] = validate_testcases(judge_mode, request);
    } else {
        normalized["testcases"] = request.contains("testcases") ? validate_testcases(judge_mode, request) : json::array();
        normalized["easy_judger"] = validate_easy_problem(request);
    }

    if (judge_mode == "functional") {
        if (!request.contains("function_details_json")) {
            throw std::runtime_error("function_details_json is required for functional mode");
        }
        normalized["function_details_json"] = normalize_function_details(request.at("function_details_json"));
    }

    if (normalized.at("judge_method") == "spj") {
        if (!request.contains("spj_source_code") || !request.at("spj_source_code").is_string() ||
            trim(request.at("spj_source_code").get<std::string>()).empty()) {
            throw std::runtime_error("spj_source_code is required when judge_method is spj");
        }
        normalized["spj_source_code"] = request.at("spj_source_code").get<std::string>();
        normalized["spj_language"] = request.value("spj_language", "cpp");
    }

    if (request.contains("judge_config")) {
        normalized["judge_config"] = normalize_judge_config(request.at("judge_config"));
    } else {
        normalized["judge_config"] = normalize_judge_config(json::object());
    }

    if (!require_existing) {
        normalized["created_at_ms"] = now_ms();
    } else {
        const auto existing = load_problem(original_problem_id);
        normalized["created_at_ms"] = existing.value("created_at_ms", now_ms());
    }

    return normalized;
}

json ProblemService::create_problem(const json& request) {
    auto problem = normalize_problem(nullptr, request, false);
    if (!postgres_enabled() && std::filesystem::exists(problem_path(problem.at("problem_id").get<std::string>()))) {
        throw std::runtime_error("problem already exists");
    }
    return save_problem(problem);
}

json ProblemService::update_problem(const std::string& problem_id, const json& request) {
    auto normalized = normalize_problem(&problem_id, request, true);
    const auto new_problem_id = normalized.at("problem_id").get<std::string>();
    if (new_problem_id != problem_id && problem_exists(new_problem_id)) {
        throw std::runtime_error("target problem_id already exists");
    }

    auto saved = save_problem(normalized);
    if (new_problem_id != problem_id) {
        delete_problem(problem_id);
    }
    return saved;
}

json ProblemService::update_testcases(const std::string& problem_id, const json& request) {
    auto problem = load_problem(problem_id);
    const auto judge_mode = problem.at("judge_mode").get<std::string>();
    problem["testcases"] = validate_testcases(judge_mode, request);
    problem["updated_at_ms"] = now_ms();
    return save_problem(problem);
}

json ProblemService::validate_problem(const json& request) const {
    auto normalized = normalize_problem(nullptr, request, false);
    return {{"ok", true},
            {"problem_id", normalized.at("problem_id")},
            {"judge_mode", normalized.at("judge_mode")},
            {"normalized", normalized}};
}

json ProblemService::list_problems() const {
    if (!postgres_enabled()) {
        json rows = json::array();
        for (const auto& entry : std::filesystem::directory_iterator(config_.storage_dir)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".json") {
                continue;
            }
            std::ifstream in(entry.path());
            json problem;
            in >> problem;
            rows.push_back(problem);
        }
        return rows;
    }

    auto result = postgres_->exec(
        "SELECT problem_code, title, description, judge_mode, judge_queue, judge_method, languages_json, tags_json, resource_limits_json, judge_config_json, "
        "created_at_ms, updated_at_ms FROM problems ORDER BY updated_at_ms DESC");
    json rows = json::array();
    for (int i = 0; i < PQntuples(result.get()); ++i) {
        rows.push_back(json{
            {"problem_id", get_value(result.get(), i, "problem_code")},
            {"title", get_value(result.get(), i, "title")},
            {"description", get_value(result.get(), i, "description")},
            {"judge_mode", get_value(result.get(), i, "judge_mode")},
            {"judge_queue", get_value(result.get(), i, "judge_queue")},
            {"judge_method", get_value(result.get(), i, "judge_method")},
            {"languages", json::parse(get_value(result.get(), i, "languages_json"))},
            {"tags", json::parse(get_value(result.get(), i, "tags_json"))},
            {"resource_limits", json::parse(get_value(result.get(), i, "resource_limits_json"))},
            {"judge_config", json::parse(get_value(result.get(), i, "judge_config_json"))},
            {"created_at_ms", std::stoll(get_value(result.get(), i, "created_at_ms"))},
            {"updated_at_ms", std::stoll(get_value(result.get(), i, "updated_at_ms"))},
        });
    }
    return rows;
}

json ProblemService::get_problem(const std::string& problem_id) const {
    return load_problem(problem_id);
}

}  // namespace nexus_gate
