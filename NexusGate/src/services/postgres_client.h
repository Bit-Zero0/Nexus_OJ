#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <libpq-fe.h>

#include "common/config.h"

namespace nexus_gate {

struct PgResultDeleter {
    void operator()(PGresult* result) const;
};

using PgResultPtr = std::unique_ptr<PGresult, PgResultDeleter>;

class PostgresClient {
public:
    explicit PostgresClient(const PostgresConfig& config);
    ~PostgresClient();

    bool enabled() const { return config_.enable; }
    const std::string& schema() const { return config_.schema; }

    PgResultPtr exec(const std::string& sql);
    PgResultPtr exec_params(const std::string& sql,
                            const std::vector<std::optional<std::string>>& params);

private:
    void connect_locked();
    void ensure_schema_locked();

    PostgresConfig config_;
    PGconn* conn_ = nullptr;
    std::mutex mutex_;
};

}  // namespace nexus_gate
