#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

// 核心头文件
#include "../src/common/config.h"
#include "../src/common/json_serializer.h"
#include "../src/common/types.h"
#include "../src/core/acm_handler.h"
#include "../src/core/execution_manager.h"
#include "../src/core/functional_handler.h"
#include "../src/utils/file_utils.h"
using namespace oj;

int main() {
  if (geteuid() != 0) {
    std::cerr << "错误: 请使用 sudo 运行此测试！(需要 setup cgroup 和 nsjail)"
              << std::endl;
    return 1;
  }

  // 确保 cgroup 根目录存在
  std::string cgroup_root = "/sys/fs/cgroup/oj";
  oj::FileUtils::create_directory(cgroup_root);

  // 步骤 1: 初始化配置
  if (!ConfigManager::getInstance().load("../config.toml")) {
    std::cerr << "错误: 无法加载 ../config.toml" << std::endl;
    return 1;
  }
  std::cout << ">>> 配置加载成功，工作目录: "
            << ConfigManager::getInstance().judger().work_dir << std::endl;

  // 步骤 2: 初始化执行管理器 (双池模型)
  ExecutionManager exec;

  // 步骤 3: 构造测试用例 (ACM 模式 - A+B 演示)
  JudgeTask acm_task;
  acm_task.submission_id = "SUB_ACM_001";
  acm_task.judge_mode = JudgeMode::ACM;
  acm_task.job_type = JobType::Submission;
  acm_task.language = "cpp";
  acm_task.code = R"(
        #include <iostream>
        int main() {
            int a, b;
            while(std::cin >> a >> b) std::cout << a + b << std::endl;
            return 0;
        }
    )";
  acm_task.testcases_json =
      R"([{"input":"1 2\n", "output":"3\n"}, {"input":"10 20\n", "output":"30\n"}])";
  acm_task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

  // 步骤 4: 构造测试用例 (Functional 模式 - 函数式演示)
  JudgeTask func_task;
  func_task.submission_id = "SUB_FUNC_002";
  func_task.judge_mode = JudgeMode::Functional;
  func_task.job_type = JobType::Submission;
  func_task.language = "cpp";
  func_task.code = R"(
        class Solution {
        public:
            int add(int a, int b) { return a + b; }
        };
    )";
  func_task.function_details_json = R"({
        "function_name": "add",
        "class_name": "Solution",
        "params": [{"type":"int", "name":"a"}, {"type":"int", "name":"b"}],
        "return_type": "int"
    })";
  func_task.testcases_json =
      R"([{"input": "1\n2", "output": "3"}, {"input": "10\n20", "output": "30"}])";
  func_task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

  // 步骤 4.5: 构造测试用例 (ACM 模式 - Python A+B)
  JudgeTask py_acm_task;
  py_acm_task.submission_id = "SUB_PY_ACM_003";
  py_acm_task.judge_mode = JudgeMode::ACM;
  py_acm_task.job_type = JobType::Submission;
  py_acm_task.language = "python";
  py_acm_task.code = R"(
import sys
for line in sys.stdin:
    parts = line.split()
    if len(parts) >= 2:
        print(int(parts[0]) + int(parts[1]))
)";
  py_acm_task.testcases_json =
      R"([{"input":"1 2\n", "output":"3\n"}, {"input":"10 20\n", "output":"30\n"}])";
  py_acm_task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

  // 步骤 4.6: 构造测试用例 (Functional 模式 - Python)
  JudgeTask py_func_task;
  py_func_task.submission_id = "SUB_PY_FUNC_004";
  py_func_task.judge_mode = JudgeMode::Functional;
  py_func_task.job_type = JobType::Submission;
  py_func_task.language = "python";
  py_func_task.code = R"(
class Solution:
    def add(self, a: int, b: int) -> int:
        return a + b
)";
  py_func_task.function_details_json = R"({
        "function_name": "add",
        "class_name": "Solution",
        "params": [{"type":"int", "name":"a"}, {"type":"int", "name":"b"}],
        "return_type": "int"
    })";
  py_func_task.testcases_json =
      R"([{"input": "1\n2", "output": "3"}, {"input": "10\n20", "output": "30"}])";
  py_func_task.rlimit = {131072, 1000, 1000, 16384, 256, 10};

  // 步骤 5: 提交任务
  std::cout << ">>> 提交测试任务到执行队列..." << std::endl;
  exec.submitTask(acm_task);
  exec.submitTask(func_task);
  exec.submitTask(py_acm_task);
  exec.submitTask(py_func_task);

  // 步骤 6: 等待所有任务完成
  std::cout << ">>> 等待线程池处理完毕 (pool.join)..." << std::endl;
  exec.join();

  std::cout << ">>> 集成测试运行结束。" << std::endl;

  return 0;
}