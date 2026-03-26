# NexusGate 产品需求文档

## 1. 定位

`NexusGate` 是 `Nexus_OJ` 的统一入口层，负责把前端与后端判题集群解耦，并提供：

- 标准判题提交入口
- EasyJudge 直接判题
- 题目录入与题目查询
- WebSocket 实时推送
- 集群状态监控

## 2. 目标能力

### G1. 标准判题入口

- 提供 `POST /api/v1/judge/submit`
- 读取题目配置
- 生成标准 `JudgeTask`
- 按 `fast / normal / heavy` 路由到 RabbitMQ

### G2. EasyJudge 入口

- 提供 `POST /api/v1/easy-judge/submit`
- 支持根据 `problem_id` 直接在网关内完成判题
- 不进入 MQ / Judger

### G3. 题目管理

- `GET /api/v1/problems`
- `GET /api/v1/problems/{id}`
- `POST /api/v1/problems`
- `PUT /api/v1/problems/{id}`
- `POST /api/v1/problems/validate`

要求：

- 支持 ACM / Functional / EasyJudge 三种模式
- 支持资源限制配置
- 支持 Validator / SPJ
- 支持表单 / JSON 双模式录题

### G4. 实时推送

- `GET /ws/v1/submission/{submission_id}`
- 订阅判题进度
- 转发 Redis `submission_updates:*`

要求：

- 握手
- 心跳
- 订阅 / 取消订阅
- 恢复订阅
- 错误码语义

### G5. 集群状态

- `GET /api/v1/cluster/stats`
- 读取 Redis `judger:stats:*`
- 聚合：
  - online
  - busy
  - unhealthy
  - utilization

## 3. 核心约束

### 标准判题

- 必须进入 RabbitMQ
- 必须支持 lane 分层
- 必须支持提交记录持久化

### 简单题

- 不进入 RabbitMQ
- 不走 Judger 沙盒
- 由 `NexusGate` 直接完成判题

### 安全

- Bearer Token 鉴权
- 基础限流
- WebSocket 连接鉴权

## 4. 技术路线

- C++ / Drogon
- Redis
- RabbitMQ
- PostgreSQL
- hiredis
- rabbitmq-c

## 5. 验收标准

1. 标准判题提交可成功路由并入队
2. EasyJudge 可直接返回结果并写入提交记录
3. Redis 状态可实时推送到 WebSocket
4. 集群状态页可看到真实 Judger 节点快照
5. 题目录入、提交、结果查看形成闭环
