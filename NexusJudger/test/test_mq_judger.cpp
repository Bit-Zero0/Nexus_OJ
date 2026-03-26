#include <iostream>
#include <thread>
#include <chrono>
#include <unistd.h>
#include "common/config.h"
#include "core/execution_manager.h"
#include "mq/rabbitmq_consumer.h"

using namespace oj;

int main() {
    if (geteuid() != 0) {
        std::cerr << "Error: Must run as root/sudo for nsjail and cgroups!" << std::endl;
        return 1;
    }

    // 1. 初始化配置
    if (!ConfigManager::getInstance().load("config.toml")) {
        std::cerr << "Failed to load config.toml" << std::endl;
        return 1;
    }

    std::cout << ">>> NexusJudger Node Starting..." << std::endl;
    std::cout << ">>> Node ID: " << ConfigManager::getInstance().judger().node_id << std::endl;

    // 2. 启动执行管理器
    ExecutionManager exec;

    // 3. 启动 MQ 消费者
    RabbitmqConsumer consumer(exec);
    if (!consumer.start()) {
        std::cerr << "Failed to start RabbitMQ consumer" << std::endl;
        return 1;
    }

    std::cout << ">>> Judger is ready and waiting for tasks..." << std::endl;

    // 保持主线程运行
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    return 0;
}
