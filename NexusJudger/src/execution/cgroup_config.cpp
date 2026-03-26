#include "cgroup_config.h" // (假设你把上面的代码保存为 CgroupConfig.h)
#include "../utils/file_utils.h"

#include <chrono>
#include <errno.h>
#include <fstream>
#include <iostream>
#include <string.h>   // for strerror
#include <sys/stat.h> // for mkdir

namespace oj {

CgroupConfig::CgroupConfig(fs::path cgroup_path)
    : cgroup_path_(std::move(cgroup_path)) {}

/**
 * @brief 创建 cgroup 目录并启用所需的控制器
 */
bool CgroupConfig::create_and_enable_controllers() {
  // 1. 创建 cgroup 目录
  if (mkdir(cgroup_path_.c_str(), 0755) == 0 || errno == EEXIST) {
    // 成功
  } else {
    std::cerr << "[Cgroup] Failed to create cgroup: " << cgroup_path_.string()
              << " (" << strerror(errno) << ")" << std::endl;
    return false;
  }

  // 2. 启用子树控制器
  // (我们必须在 *父* 目录的 cgroup.subtree_control 中启用)
  fs::path parent_path = cgroup_path_.parent_path();
  return FileUtils::write_file(parent_path.string() + "/cgroup.subtree_control",
                               "+cpu +memory +pids");
}

// --- 设置限制 ---
bool CgroupConfig::set_cpu_max(const size_t max) {
  // std::cerr << "Failed to write cpu.max: " << cgroup_path_ << " (" <<
  // strerror(errno) << ")" << std::endl;
  return FileUtils::write_file(cgroup_path_.string() + "/cpu.max",
                               std::to_string(max));
}

bool CgroupConfig::set_memory_max(const size_t limit_mb) {
  return FileUtils::write_file(cgroup_path_.string() + "/memory.max",
                               std::to_string(limit_mb * 1024 * 1024));
}

bool CgroupConfig::set_pids_max(const size_t max_pids) {
  return FileUtils::write_file(cgroup_path_.string() + "/pids.max",
                               std::to_string(max_pids));
}

bool CgroupConfig::set_cpu_weight(const size_t weight) {
  return FileUtils::write_file(cgroup_path_.string() + "/cpu.weight",
                               std::to_string(weight));
}

/**
 * @brief 将一个进程移动到此 cgroup
 */
bool CgroupConfig::move_process_to_cgroup(pid_t pid) {
  // (这是 container.cpp 中修复过的版本)
  std::string file = cgroup_path_.string() + "/cgroup.procs";
  std::ofstream ofs(file);

  if (!ofs) {
    std::cerr << "[Cgroup] Failed to open " << file << " (" << strerror(errno)
              << ")" << std::endl;
    return false;
  }
  ofs << pid << std::flush;
  if (ofs.fail()) {
    std::cerr << "[Cgroup] Failed to write PID " << pid << " to " << file
              << " (" << strerror(errno) << ")" << std::endl;
    ofs.close();
    return false;
  }
  ofs.close();
  return !ofs.fail();
}

/**
 * @brief 监控 cgroup (用于调试)
 */
void CgroupConfig::monitor_cgroup(bool &stop_monitor) {
  while (!stop_monitor) {
    std::string file = cgroup_path_.string() + "/memory.current";
    std::ifstream ifs(file);
    if (ifs) {
      std::string usage;
      ifs >> usage;
      std::cout << "[Monitor] Current memory usage: " << usage << " bytes"
                << std::endl;
    }

    // (你可以添加更多监控, 如 memory.events)

    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
}

void CgroupConfig::remove_cgroup() { fs::remove_all(cgroup_path_); }

} // namespace oj