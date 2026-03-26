# NexusGate

`NexusGate` 是 `Nexus_OJ` 的统一入口网关，负责：

- 题目录入与题目读取
- 标准判题提交
- EasyJudge 直接判题
- Redis -> WebSocket 实时桥接
- Judger 集群状态查询
- PostgreSQL 中的题目 / 提交记录管理

## 当前功能

### 提交与判题

- `POST /api/v1/judge/submit`
  标准 ACM / Functional 提交入口
- `POST /api/v1/easy-judge/submit`
  简单题提交入口，支持直接传 `problem_id + answer`
- 队列路由：
  - `fast`
  - `normal`
  - `heavy`

### 实时推送

- `GET /ws/v1/submission/{submission_id}`
- 支持：
  - 握手消息
  - 订阅 / 取消订阅
  - 心跳
  - 恢复订阅
  - 错误码语义

### 题目管理

- `GET /api/v1/problems`
- `GET /api/v1/problems/{id}`
- `POST /api/v1/problems`
- `PUT /api/v1/problems/{id}`
- `POST /api/v1/problems/validate`

### 提交记录

- `GET /api/v1/submissions`
- `GET /api/v1/submissions/{id}`

### 集群状态

- `GET /api/v1/cluster/stats`
- 数据来源：Redis `judger:stats:*`

## 题目模式

### ACM

- 标准输入输出
- 支持 Validator / SPJ
- 支持按语言配置资源限制

### Functional

- LeetCode 风格函数签名
- 支持表单 / JSON 双模式录题
- 提交模板自动生成

### EasyJudge

- 判断题
- 单选题
- 多选题
- 由 `NexusGate` 直接判题，不进入 MQ / Judger 沙盒
- 支持选项描述
- 支持表单 / JSON 双模式录题

## 构建

依赖：

- Drogon
- hiredis
- rabbitmq-c
- PostgreSQL client (`libpq`)

```bash
cd /home/fmy/Nexus_OJ/NexusGate
cmake -S . -B build
cmake --build build -j4
```

## 启动

单文件模式：

```bash
./build/nexus_gate ./config.toml
```

分层配置模式：

```bash
NEXUSGATE_ENV=dev ./build/nexus_gate ./config
```

当前支持：

- `config/base.toml`
- `config/dev.toml`
- `config/test.toml`
- `config/prod.toml`

## 鉴权

默认启用简单 Bearer Token：

- HTTP：`Authorization: Bearer <token>`
- WebSocket：`Authorization` 或 `?token=...`

## 关键说明

- 标准判题会先路由到 `fast / normal / heavy`
- EasyJudge 不经过 RabbitMQ
- Redis 既承担 Pub/Sub，也承担集群状态缓存
- PostgreSQL 当前已经接入题目和提交持久化
- 题目支持按语言设置资源限制：
  - `time_limit_ms`
  - `memory_limit_kb`

## 关联文档

- [NexusGate_PRD.md](/home/fmy/Nexus_OJ/NexusGate_PRD.md)
- [NexusGate_Design_Status.md](/home/fmy/Nexus_OJ/NexusGate_Design_Status.md)
- [SystemArchitecture.md](/home/fmy/Nexus_OJ/SystemArchitecture.md)
