#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <queue>
#include <memory>
#include <hiredis/hiredis.h>
#include "../common/config.h"

namespace oj {

/**
 * @brief 线程安全的 Redis 连接池管理器
 * 提供高并发环境下的 Publish 功能
 */
class RedisManager {
public:
    static RedisManager& getInstance() {
        static RedisManager instance;
        return instance;
    }

    /**
     * @brief 初始化连接池
     */
    bool init();

    /**
     * @brief 发布消息到指定频道
     */
    bool publish(const std::string& channel, const std::string& message);

    /**
     * @brief 将字符串值写入 key 并设置过期时间
     */
    bool setWithTTL(const std::string& key, const std::string& value, int ttl_sec);

    /**
     * @brief 删除指定 key
     */
    bool del(const std::string& key);

    /**
     * @brief 释放资源
     */
    void close();

private:
    RedisManager() : port_(6379) {}
    ~RedisManager() { close(); }

    // 获取一个可用连接
    redisContext* getConnection();
    // 归还连接
    void releaseConnection(redisContext* ctx);

    std::string host_;
    int port_;
    std::string password_;
    
    std::mutex mutex_;
    std::queue<redisContext*> pool_;
    int pool_size_ = 10;
};

} // namespace oj
