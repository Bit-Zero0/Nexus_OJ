#include <iostream>
#include <csignal>
#include <thread>
#include <atomic>
#include <chrono>
#include "common/config.h"
#include "core/execution_manager.h"
#include "mq/rabbitmq_consumer.h"
#include "services/node_reporter.h"

using namespace oj;

std::atomic<bool> g_shutdown_requested{false};

/**
 * @brief 优雅退出处理
 */
void signalHandler(int signum) {
    (void)signum;
    g_shutdown_requested = true;
}

int main(int argc, char* argv[]) {
    // 0. 注册信号
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    std::cout << "===========================================" << std::endl;
    std::cout << "      NexusJudger Service Starting...      " << std::endl;
    std::cout << "===========================================" << std::endl;

    // 1. 加载配置
    std::string config_path = (argc > 1) ? argv[1] : "config.toml";
    if (!ConfigManager::getInstance().load(config_path)) {
        std::cerr << "[Main] Failed to load config from: " << config_path << std::endl;
        return 1;
    }
    std::cout << "[Main] Config loaded successfully." << std::endl;

    try {
        // 2. 初始化执行管理器 (计算池与 IO 池)
        ExecutionManager exec_manager;
        std::cout << "[Main] ExecutionManager initialized (Pool size: " 
                  << ConfigManager::getInstance().judger().compute_threads << "C/" 
                  << ConfigManager::getInstance().judger().io_threads << "I)" << std::endl;

        // 3. 启动 MQ 消费者
        RabbitmqConsumer mq_consumer(exec_manager);
        NodeReporter node_reporter(exec_manager);
        
        if (!mq_consumer.start()) {
            std::cerr << "[Main] Failed to start RabbitMQ consumer. Exiting." << std::endl;
            return 1;
        }

        std::cout << "[Main] Judger is now ONLINE and listening for tasks." << std::endl;
        std::cout << "[Main] Press Ctrl+C to stop." << std::endl;

        // 4. 等待停止信号，再按“先停消费、再排空确认、最后停线程池”的顺序优雅退出
        const auto report_interval = std::max(1, ConfigManager::getInstance().redis().report_interval_sec);
        auto next_report_at = std::chrono::steady_clock::now();
        while (!g_shutdown_requested.load() && !mq_consumer.has_fatal_error()) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= next_report_at) {
                if (!node_reporter.report_once()) {
                    std::cerr << "[Main] Failed to publish node heartbeat." << std::endl;
                }
                next_report_at = now + std::chrono::seconds(report_interval);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        if (mq_consumer.has_fatal_error()) {
            std::cerr << "[Main] RabbitMQ consumer stopped unexpectedly." << std::endl;
        }

        std::cout << "[Main] Shutdown requested. Stopping consumer..." << std::endl;
        mq_consumer.stop();
        mq_consumer.join();

        std::cout << "[Main] Consumer drained. Stopping execution pools..." << std::endl;
        exec_manager.stop();

        exec_manager.join();
        node_reporter.clear();

        if (mq_consumer.has_fatal_error()) {
            return 1;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "[Main] Critical error: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "[Main] NexusJudger service stopped." << std::endl;
    return 0;
}
