#include "services/postgres_client.h"

#include <sstream>
#include <stdexcept>

namespace nexus_gate {

namespace {

void check_result_status(PGresult* result, const std::string& sql) {
    const auto status = PQresultStatus(result);
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
        const auto* message = PQresultErrorMessage(result);
        throw std::runtime_error("postgres query failed: " + sql + " | " +
                                 (message == nullptr ? std::string("unknown error") : std::string(message)));
    }
}

}  // namespace

void PgResultDeleter::operator()(PGresult* result) const {
    if (result != nullptr) {
        PQclear(result);
    }
}

PostgresClient::PostgresClient(const PostgresConfig& config) : config_(config) {
    if (!config_.enable) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    connect_locked();
    ensure_schema_locked();
}

PostgresClient::~PostgresClient() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (conn_ != nullptr) {
        PQfinish(conn_);
        conn_ = nullptr;
    }
}

void PostgresClient::connect_locked() {
    if (conn_ != nullptr) {
        PQfinish(conn_);
        conn_ = nullptr;
    }

    std::ostringstream conninfo;
    conninfo << "host=" << config_.host << " port=" << config_.port << " user=" << config_.user
             << " password=" << config_.password << " dbname=" << config_.database;
    conn_ = PQconnectdb(conninfo.str().c_str());
    if (conn_ == nullptr || PQstatus(conn_) != CONNECTION_OK) {
        const std::string error = conn_ == nullptr ? "unable to allocate PGconn" : PQerrorMessage(conn_);
        throw std::runtime_error("postgres connect failed: " + error);
    }
}

void PostgresClient::ensure_schema_locked() {
    const auto schema_sql = "CREATE SCHEMA IF NOT EXISTS " + config_.schema;
    auto schema_result = PgResultPtr(PQexec(conn_, schema_sql.c_str()));
    check_result_status(schema_result.get(), schema_sql);

    const auto search_path_sql = "SET search_path TO " + config_.schema + ", public";
    auto search_path_result = PgResultPtr(PQexec(conn_, search_path_sql.c_str()));
    check_result_status(search_path_result.get(), search_path_sql);
}

PgResultPtr PostgresClient::exec(const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enable) {
        throw std::runtime_error("postgres is disabled");
    }
    if (conn_ == nullptr || PQstatus(conn_) != CONNECTION_OK) {
        connect_locked();
        ensure_schema_locked();
    }

    auto result = PgResultPtr(PQexec(conn_, sql.c_str()));
    check_result_status(result.get(), sql);
    return result;
}

PgResultPtr PostgresClient::exec_params(const std::string& sql,
                                        const std::vector<std::optional<std::string>>& params) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!config_.enable) {
        throw std::runtime_error("postgres is disabled");
    }
    if (conn_ == nullptr || PQstatus(conn_) != CONNECTION_OK) {
        connect_locked();
        ensure_schema_locked();
    }

    std::vector<const char*> values;
    values.reserve(params.size());
    for (const auto& param : params) {
        values.push_back(param.has_value() ? param->c_str() : nullptr);
    }

    auto result = PgResultPtr(PQexecParams(conn_,
                                           sql.c_str(),
                                           static_cast<int>(params.size()),
                                           nullptr,
                                           values.data(),
                                           nullptr,
                                           nullptr,
                                           0));
    check_result_status(result.get(), sql);
    return result;
}

}  // namespace nexus_gate
