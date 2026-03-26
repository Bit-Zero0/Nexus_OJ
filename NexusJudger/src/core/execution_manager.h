#pragma once

#include <boost/asio/thread_pool.hpp>
#include <boost/asio/post.hpp>
#include <functional>
#include <memory>
#include <iostream>
#include <system_error>
#include <filesystem>
#include <atomic>
#include "../common/config.h"
#include "../common/types.h"
#include "task_dispatcher.h"
#include "../execution/sandbox_runner.h"
#include "../services/redis_manager.h"
#include "../common/json_serializer.h"

namespace fs = std::filesystem;

namespace oj {

class ExecutionManager {
public:
    using CompletionCallback = std::function<void(const JudgeTask&, const JudgeReport&)>;

    ExecutionManager() {
        const auto& conf = ConfigManager::getInstance().judger();
        
        // 计算池：处理编译、沙盒执行 (CPU 密集)
        compute_pool_ = std::make_unique<boost::asio::thread_pool>(conf.compute_threads);
        
        // IO 池：处理数据库写入、Redis、MQ Ack (IO 密集)
        io_pool_ = std::make_unique<boost::asio::thread_pool>(conf.io_threads);

        // 初始化 Redis
        if (!RedisManager::getInstance().init()) {
            std::cerr << "[ExecutionManager] Warning: RedisManager init failed. Real-time updates disabled." << std::endl;
        }
    }

    int activeTaskCount() const {
        return active_tasks_.load();
    }

    int computeCapacity() const {
        return ConfigManager::getInstance().judger().compute_threads;
    }

    // 提供对外的统一入口，完全封装内部派发、执行、与清理细节
    void submitTask(const JudgeTask& task, CompletionCallback on_complete = {}) {
        // 初始推送：Pending -> Judging
        pushStatus(task.submission_id, "judging");
        active_tasks_.fetch_add(1);

        postCompute([this, task, on_complete = std::move(on_complete)]() mutable {
            std::cout << "[Compute] 开始处理任务: " << task.submission_id 
                      << " | 模式: " << (task.judge_mode == JudgeMode::ACM ? "ACM" : "Functional")
                      << " | 语言: " << task.language << std::endl;

            // 状态推送：正在编译/运行
            pushStatus(task.submission_id, "processing");

            JudgeReport report;
            fs::path work_dir = ConfigManager::getInstance().judger().work_dir;
            fs::path task_dir = work_dir / task.submission_id;
            fs::create_directories(task_dir);

            // 重要：设置沙盒工作目录
            oj::SandboxRunner sandbox;
            sandbox.setup_workdir(task_dir.string());

            try {
                // 使用 TaskDispatcher 工厂分发任务
                auto handler = TaskDispatcher::dispatch(task, task_dir);
                report = handler->run();
            } catch (const std::exception& e) {
                report.overall_status = JudgeStatus::InternalError;
                report.compile_output = std::string("Dispatcher error: ") + e.what();
            }

            // 2. 计算完成，嵌套提交到 IO 池 (IOPool) 处理后续逻辑
            postIO([this,
                    task,
                    report = std::move(report),
                    task_dir,
                    sub_id = task.submission_id,
                    on_complete = std::move(on_complete)]() mutable {
                std::cout << "[IO] 任务 " << sub_id << " 判题结束，最终状态: " 
                          << static_cast<int>(report.overall_status) << std::endl;
                
                // 推送最终结果
                pushResult(sub_id, report);
                
                if (report.overall_status != JudgeStatus::Accepted) {
                    std::cout << "  [Error Detail] " << report.compile_output.value_or("No additional details") << std::endl;
                }
                
                // GC 机制: 清理临时沙盒测试文件
                std::error_code ec;
                fs::remove_all(task_dir, ec);
                if (ec) {
                    std::cerr << "[IO-GC] 警告: 无法清理工作目录 " << task_dir << ": " << ec.message() << std::endl;
                } else {
                    // std::cout << "[IO-GC] 沙盒目录自动回收成功 (" << task_dir << ")" << std::endl;
                }

                if (on_complete) {
                    on_complete(task, report);
                }
                active_tasks_.fetch_sub(1);
            });
        });
    }

private:
    void pushStatus(const std::string& submission_id, const std::string& status) {
        json j = {
            {"submission_id", submission_id},
            {"type", "status_update"},
            {"status", status},
            {"timestamp", time(nullptr)}
        };
        RedisManager::getInstance().publish("submission_updates:" + submission_id, j.dump());
    }

    void pushResult(const std::string& submission_id, const JudgeReport& report) {
        json j;
        to_json(j, report);
        j["type"] = "final_result";
        j["timestamp"] = time(nullptr);
        RedisManager::getInstance().publish("submission_updates:" + submission_id, j.dump());
        
        // 同时发布到一个全局频道，供管理员或监控聚合
        RedisManager::getInstance().publish("submission_updates:all", j.dump());
    }

public:
    template<typename F>
    void postCompute(F&& f) {
        boost::asio::post(*compute_pool_, std::forward<F>(f));
    }

    template<typename F>
    void postIO(F&& f) {
        boost::asio::post(*io_pool_, std::forward<F>(f));
    }

    void stop() {
        compute_pool_->stop();
        io_pool_->stop();
    }

    void join() {
        compute_pool_->join();
        io_pool_->join();
    }

private:
    std::unique_ptr<boost::asio::thread_pool> compute_pool_;
    std::unique_ptr<boost::asio::thread_pool> io_pool_;
    std::atomic<int> active_tasks_{0};
};

} // namespace oj
