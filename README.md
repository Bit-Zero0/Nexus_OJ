# Nexus_OJ

`Nexus_OJ` 是一个以 C++ 为核心实现的分布式在线评测系统，当前仓库包含三个主要模块：

- `NexusGate`
  统一入口网关，负责录题、提交、实时推送、集群状态、EasyJudger
- `NexusJudger`
  分布式判题节点，负责 ACM / Functional / SPJ / Validator 判题
- `NexusOJFrontend`
  Vue 3 前端，提供题库、提交、实时结果、录题管理、集群监控

## 当前能力

- ACM / Functional / EasyJudge 三种题目模式
- RabbitMQ 分层队列：`fast / normal / heavy`
- Redis Pub/Sub 实时推送
- PostgreSQL 题目与提交持久化
- EasyJudge 直接由 `NexusGate` 判题
- Judger 延迟 `ack`、失败重试、死信队列、自动重连
- 前端录题、提交、提交详情、集群监控

## 目录结构

```txt
Nexus_OJ/
├── NexusGate/
├── NexusJudger/
├── NexusOJFrontend/
├── SystemArchitecture.md
├── PRD.md
├── NexusGate_PRD.md
└── NexusGate_Design_Status.md
```

## 推荐阅读顺序

1. [README.md](/home/fmy/Nexus_OJ/README.md)
2. [SystemArchitecture.md](/home/fmy/Nexus_OJ/SystemArchitecture.md)
3. [PRD.md](/home/fmy/Nexus_OJ/PRD.md)
4. [NexusGate_Design_Status.md](/home/fmy/Nexus_OJ/NexusGate_Design_Status.md)

## 快速启动

### 1. 启动依赖

需要准备：

- PostgreSQL
- Redis
- RabbitMQ

### 2. 启动 NexusGate

```bash
cd /home/fmy/Nexus_OJ/NexusGate
cmake -S . -B build
cmake --build build -j4
./build/nexus_gate ./config.toml
```

### 3. 启动 NexusJudger

根据 lane 选择配置：

```bash
cd /home/fmy/Nexus_OJ/NexusJudger
cmake -S . -B build
cmake --build build -j4
./build/nexus_judger ./config.normal.toml
```

也可以按机器职责分别启动：

- `config.fast.toml`
- `config.normal.toml`
- `config.heavy.toml`

### 4. 启动前端

```bash
cd /home/fmy/Nexus_OJ/NexusOJFrontend
npm install
npm run dev
```

默认会请求：

- `http://127.0.0.1:8848`

如需修改，可通过前端环境变量调整。

## 核心接口

### 判题

- `POST /api/v1/judge/submit`
- `POST /api/v1/easy-judge/submit`
- `GET /ws/v1/submission/{submission_id}`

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

## 题目模式说明

### ACM

- 标准输入输出
- 支持 Validator / SPJ
- 支持按语言设置资源限制

### Functional

- LeetCode 风格函数签名
- 前端录题支持表单 / JSON 双模式
- 提交模板会自动生成 `class Solution`

### EasyJudge

- 判断题
- 单选题
- 多选题
- 题目由 `NexusGate` 直接判题，不经过 Judger 队列
- 录题支持表单 / JSON 双模式

## 文档说明

- [SystemArchitecture.md](/home/fmy/Nexus_OJ/SystemArchitecture.md)
  当前系统总体架构与数据流
- [PRD.md](/home/fmy/Nexus_OJ/PRD.md)
  项目总体需求文档
- [NexusGate_PRD.md](/home/fmy/Nexus_OJ/NexusGate_PRD.md)
  网关模块需求文档
- [NexusGate_Design_Status.md](/home/fmy/Nexus_OJ/NexusGate_Design_Status.md)
  `NexusGate` 当前设计状态、已实现能力和待做项
