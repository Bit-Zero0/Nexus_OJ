#pragma once

#include <string>
#include <filesystem>
#include <thread>
#include <sys/types.h> // for pid_t

namespace fs = std::filesystem;

namespace oj {

/**
 * @brief 封装 Cgroup v2 的所有操作
 * * 在父进程中被创建和使用, 用于限制子进程
 */
class CgroupConfig {
public:
    CgroupConfig(fs::path cgroup_path);

    /**
     * @brief 创建 cgroup 目录并启用所需的控制器
     * @return true 成功
     */
    bool create_and_enable_controllers();

    // --- 设置限制 ---
    bool set_cpu_max(const size_t max);
    bool set_memory_max(const size_t limit_mb);
    bool set_pids_max(const size_t max_pids);
    bool set_cpu_weight(const size_t weight);

    /**
     * @brief 将一个进程移动到此 cgroup
     * @param pid 要移动的进程 PID
     * @return true 成功
     */

    /**
     * @brief 监控 cgroup (用于调试)
     */
    void monitor_cgroup(bool& stop_monitor);

    void remove_cgroup();

    bool move_process_to_cgroup(pid_t pid);


private:
    fs::path cgroup_path_;
};

} // namespace oj