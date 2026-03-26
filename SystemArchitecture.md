# Nexus_OJ 总体架构设计

## 1. 架构目标

`Nexus_OJ` 采用“网关 + 消息队列 + 判题节点 + 实时状态总线”的分布式架构，目标是：

- 隔离前端与判题机
- 用消息队列削峰填谷
- 用 Redis 传递实时状态
- 用 PostgreSQL 保留业务数据
- 用多节点 Judger 支撑横向扩展

## 2. 逻辑架构

```mermaid
graph TD
    User((User / Frontend))

    User -->|HTTP / REST| Gate[NexusGate]
    User -->|WebSocket| Gate

    Gate -->|ACM / Functional Submit| MQ[(RabbitMQ)]
    Gate -->|EasyJudge Submit| Easy[EasyJudger in Gate]
    Easy -->|Persist Result| DB[(PostgreSQL)]
    Easy -->|Publish Update| Redis[(Redis)]

    MQ -->|fast| JF[NexusJudger Fast]
    MQ -->|normal| JN[NexusJudger Normal]
    MQ -->|heavy| JH[NexusJudger Heavy]

    JF --> Redis
    JN --> Redis
    JH --> Redis

    JF --> DB
    JN --> DB
    JH --> DB

    Gate -->|Subscribe Status| Redis
    Gate -->|Read Cluster Stats| Redis
    Gate -->|Read / Write Problems & Submissions| DB
```

## 3. 核心模块

### 3.1 NexusGate

技术栈：

- C++
- Drogon
- hiredis
- rabbitmq-c
- libpq

职责：

- 鉴权与限流
- 题目录入与题目读取
- 标准判题任务下发
- EasyJudge 快速判题
- WebSocket 结果推送
- 集群状态查询
- 提交记录管理

### 3.2 NexusJudger

职责：

- 消费 RabbitMQ 判题任务
- 执行编译、运行、输出比对
- 支持：
  - ACM
  - Functional
  - Validator
  - SPJ
- 将实时状态写入 Redis
- 将最终结果写入 PostgreSQL

并发模型：

- `Compute Pool`
  编译、执行、比对
- `I/O Pool`
  Redis、MQ 回调、清理、落库

消息可靠性：

- 延迟 `ack`
- 失败重试
- 死信队列
- MQ 断线自动重连

### 3.3 NexusOJFrontend

职责：

- 题库展示
- 题目详情
- 提交 / 作答
- 实时结果页
- 录题后台
- 集群监控页

## 4. 数据流

### 4.1 ACM / Functional

1. 前端调用 `POST /api/v1/judge/submit`
2. `NexusGate` 读取题目配置并构造 `JudgeTask`
3. 根据题目特征与集群快照选择 `fast / normal / heavy`
4. RabbitMQ 投递任务
5. `NexusJudger` 消费任务并判题
6. 判题状态发布到 Redis
7. `NexusGate` 订阅 Redis 并转发到 WebSocket
8. 最终结果写入 PostgreSQL

### 4.2 EasyJudge

1. 前端调用 `POST /api/v1/easy-judge/submit`
2. `NexusGate` 根据 `problem_id` 读取题目
3. 直接在网关内判题
4. 结果写 PostgreSQL
5. 结果发布到 Redis
6. WebSocket 实时推送给前端

EasyJudge 不经过 RabbitMQ，也不进入 Judger 队列。

## 5. 队列分层

标准判题使用三层队列：

- `judge_tasks_fast`
- `judge_tasks`
- `judge_tasks_heavy`

设计原则：

- `fast`
  轻量任务、短时任务
- `normal`
  常规 ACM / Functional
- `heavy`
  大时限、大内存、复杂判题

Judger 节点通常按 lane 启动多个实例，而不是由网关指定具体机器。

## 6. 存储与中间件

### PostgreSQL

当前主要承载：

- `problems`
- `problem_testcases`
- `submissions`

### Redis

承载：

- `submission_updates:*`
- `judger:stats:{node_id}`

### RabbitMQ

承载：

- 标准判题任务
- 重试队列
- 死信队列

## 7. 配置

系统使用 TOML 配置。

当前已支持：

- `dev / test / prod` 分层
- 环境变量覆盖

主要配置域：

- `[rabbitmq]`
- `[redis]`
- `[database]`
- `[gate]`
- `[judger]`
- `[routing]`

## 8. 当前设计结论

当前架构已经具备完整闭环：

- 录题
- 提交
- 判题
- 实时推送
- 结果持久化
- 集群状态

后续重点应放在：

- 文档完善
- 批量导入题目
- 更多测试
- 更强的可观测性
