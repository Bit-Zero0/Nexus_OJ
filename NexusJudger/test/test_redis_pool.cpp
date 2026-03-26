#include "services/redis_manager.h"
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>

using namespace oj;

int main() {
    // 1. 初始化配置 (假设当前目录下有 config.toml)
    if (!ConfigManager::getInstance().load("config.toml")) {
        std::cerr << "Failed to load config.toml" << std::endl;
        return 1;
    }

    // 2. 初始化 RedisManager
    if (!RedisManager::getInstance().init()) {
        std::cerr << "Failed to init RedisManager" << std::endl;
        return 1;
    }

    std::cout << ">>> RedisManager initial success. Starting stress test..." << std::endl;

    const int thread_num = 10;
    const int task_per_thread = 50;
    std::vector<std::thread> threads;

    auto start_time = std::chrono::steady_clock::now();

    for (int i = 0; i < thread_num; ++i) {
        threads.emplace_back([i, task_per_thread]() {
            for (int j = 0; j < task_per_thread; ++j) {
                std::string msg = "{\"submission_id\": \"TEST_STRESS_" + std::to_string(i) + "_" + std::to_string(j) + "\", \"status\": \"running\"}";
                if (!RedisManager::getInstance().publish("submission_updates", msg)) {
                    std::cerr << "Thread " << i << " failed to publish" << std::endl;
                }
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();

    std::cout << ">>> Stress test finished." << std::endl;
    std::cout << ">>> Total messages: " << thread_num * task_per_thread << std::endl;
    std::cout << ">>> Total time: " << duration << " ms" << std::endl;
    std::cout << ">>> QPS: " << (thread_num * task_per_thread * 1000.0 / duration) << std::endl;

    return 0;
}
