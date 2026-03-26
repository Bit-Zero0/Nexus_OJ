#pragma once

#include <string>

#include "../core/execution_manager.h"

namespace oj {

class NodeReporter {
public:
    explicit NodeReporter(const ExecutionManager& exec_manager);

    bool report_once() const;
    void clear() const;

private:
    std::string stats_key() const;
    std::string detect_lane() const;
    double current_cpu_usage() const;
    double current_memory_usage() const;

    const ExecutionManager& exec_manager_;
};

}  // namespace oj
