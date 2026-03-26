# NexusGate Design Status

> 当前以本节为准。下方旧内容保留作为历史记录，不再代表最新状态。

## 当前有效版本

### 当前定位

`NexusGate` 已经进入“可联调业务网关”阶段，而不是单纯的网关原型。

当前闭环已经具备：

- 题目录入
- 标准判题提交
- EasyJudge 直接判题
- PostgreSQL 持久化
- Redis -> WebSocket 实时推送
- 集群状态查询
- 前端录题、提交、结果查看

### 已实现

- 标准判题接口：`POST /api/v1/judge/submit`
- 简单题接口：`POST /api/v1/easy-judge/submit`
- 题目接口：
  - `GET /api/v1/problems`
  - `GET /api/v1/problems/{id}`
  - `POST /api/v1/problems`
  - `PUT /api/v1/problems/{id}`
  - `POST /api/v1/problems/validate`
- 提交记录接口：
  - `GET /api/v1/submissions`
  - `GET /api/v1/submissions/{id}`
- WebSocket：`GET /ws/v1/submission/{submission_id}`
- 集群状态：`GET /api/v1/cluster/stats`

### 题目模式

- `ACM`
- `Functional`
- `EasyJudge`

其中：

- 标准判题走 RabbitMQ
- EasyJudge 不走 RabbitMQ，由网关直接判题

### 当前设计结论

当前后续重点应放在：

- 文档固化
- 批量导入题目
- 更完整测试
- EasyJudge 与录题体验优化
- 可观测性补齐

## 1. 当前定位

`NexusGate` 是 `Nexus_OJ` 的统一入口网关，负责：

- 接收外部判题请求
- 将判题任务投递到 RabbitMQ
- 订阅 Redis 实时状态并桥接到 WebSocket
- 提供集群状态查询能力
- 在网关内处理无需进入沙盒的 `EasyJudger`

当前阶段的总体目标不是“做完整平台能力”，而是优先支撑判题主链路，确保网关、消息队列、Judger、前端实时推送之间的闭环稳定。

---

## 2. 已实现功能

### 2.1 判题提交入口

- 已实现 `POST /api/v1/judge/submit`
- 接收标准 `JudgeTask` 请求
- 复用 `NexusJudger` 的任务协议
- 将任务投递到 RabbitMQ `judge_tasks`

### 2.2 WebSocket 单题订阅

- 已实现 `GET /ws/v1/submission/{submission_id}`
- 前端可以订阅某个 `submission_id` 的判题状态
- 网关内部维护 `submission_id -> WebSocketConnection` 的映射关系

### 2.3 Redis Pub/Sub 桥接

- 已实现 Redis `PSUBSCRIBE submission_updates:*`
- 收到 Redis 频道消息后，按 `submission_id` 单播到对应 WebSocket 连接
- 具备基础自动重连能力

### 2.4 集群状态查询

- 已实现 `GET /api/v1/cluster/stats`
- 从 Redis 中读取 `judger:stats:*`
- 聚合输出在线节点数与繁忙节点数

### 2.5 鉴权与限流

- 已实现简单 Bearer Token 鉴权
- 已实现基于内存的请求限流
- HTTP 与 WebSocket 都会经过基本鉴权校验

### 2.6 EasyJudger

- 已实现 `POST /api/v1/easy-judge/submit`
- 当前支持题型：
  - `true_false`
  - `single_choice`
  - `multiple_choice`
- 判题完成后会发布到 Redis `submission_updates:{submission_id}`
- 前端可以沿用现有 WebSocket 订阅机制接收结果

### 2.7 EasyJudger 元数据约束

已支持以下题型元数据：

- `options`
- `min_selections`
- `max_selections`
- `allow_partial_credit`
- `full_score`

已实现的约束逻辑：

- 用户答案必须落在 `options` 白名单中
- 标准答案必须落在 `options` 白名单中
- 选择数量必须满足 `min_selections` / `max_selections`
- 多选题可根据 `allow_partial_credit` 支持部分得分

### 2.8 构建与测试

- `NexusGate` 已可成功编译
- 已有 `EasyJudger` 单测
- 已做过真实 HTTP 烟测

---

## 3. 当前待做功能

以下待做项已经按当前项目阶段重新排序。

### 3.1 高优先级

#### A. 录题接口

需求背景：

- 后续前端需要方便地录入题目、测试用例、题型配置、EasyJudger 元数据

建议接口方向：

- `POST /api/v1/problems`
- `PUT /api/v1/problems/{id}`
- `POST /api/v1/problems/{id}/testcases`
- `POST /api/v1/problems/validate`

录题接口应至少覆盖：

- 题目基础信息
- 判题模式选择
- 测试用例录入
- EasyJudger 元数据录入
- 提交前的结构校验

#### B. 完整的 WebSocket 语义

当前 WebSocket 仅支持“建立连接后订阅单个 submission”，语义仍不完整。

高优先级待补：

- 订阅确认消息
- 错误码约定
- 取消订阅机制
- 心跳机制
- 重复订阅处理
- 断线恢复策略
- 重连后恢复订阅策略
- 消息序号或时间戳语义约定

这部分很重要，因为它直接影响前端实时判题体验与连接稳定性。

#### C. 更合理的集群监控实现

当前实现存在明显工程化缺口：

- 使用 Redis `KEYS`，不适合线上
- 没有严格节点过期判断
- 没有稳定的“繁忙度”计算模型

高优先级改进方向：

- 使用 `SCAN` 代替 `KEYS`
- 引入心跳过期判断
- 建立统一的节点状态结构
- 聚合出更清晰的集群视图：
  - online
  - busy
  - unhealthy
  - capacity
  - active_tasks

#### D. 配置分层

当前配置还比较单薄，后续复杂度上来后会成为阻碍。

需要补齐：

- `dev/test/prod` 分层
- 环境变量覆盖
- 敏感信息外置
- 配置默认值和校验
- 运行期配置说明文档

#### E. 更完整测试

当前测试覆盖仍不足。

需要补齐：

- HTTP 集成测试
- WebSocket 联调测试
- Redis 断连/重连测试
- RabbitMQ 发布失败测试
- EasyJudger 错误路径测试
- 网关整体烟测脚本

### 3.2 中优先级

#### A. 负载感知分发

因为系统已经使用 RabbitMQ 做削峰填谷，所以不建议让网关直接“指定某一台 Judger”。

更合理的方案是：

- 网关基于 Redis 中的集群负载做“任务分类路由”
- 任务最终仍进入 MQ
- Judger 节点按能力订阅不同队列

推荐队列分层：

- `judge_tasks_fast`
- `judge_tasks_normal`
- `judge_tasks_heavy`

推荐节点分工：

- 轻量节点优先消费 `fast`
- 普通节点消费 `normal`
- 高配节点优先消费 `heavy`

这样做的优点：

- 不破坏 MQ 解耦
- 不需要网关绑定具体 Judger
- 扩容简单
- 故障处理简单
- 负载感知只影响“进入哪个队列”

建议 Redis 中每个 Judger 节点维护：

- `active_tasks`
- `capacity`
- `cpu_usage`
- `memory_usage`
- `last_heartbeat`
- `supported_modes`
- `supported_languages`

未来的路由策略可以基于：

- 题目类型
- 语言
- 时限/内存限制
- 是否 SPJ
- 是否 Functional
- 当前各类节点繁忙程度

#### B. RabbitMQ 发布优化

当前 MQ 发布是同步短连接实现，可用但不够高效。

后续可优化：

- 长连接
- 连接池
- confirm 模式
- 失败重试
- 更清晰的异常分类

#### C. EasyJudger 题型扩展

当前只覆盖了最基础的简单题。

后续可扩展：

- 填空题
- 配对题
- 关键词题
- 多空题
- 带更复杂部分分规则的题型

### 3.3 低优先级

#### A. JWT 鉴权

当前阶段可以先保持简单 Token 方案。

原因：

- 当前重点仍是判题主链路
- 鉴权复杂度暂时不是主阻塞项
- 等用户体系/权限体系成型后再升级更合理

#### B. 持久化落库

当前网关还不急于承担结果落库逻辑。

原因：

- 现阶段应优先保证提交流、消息流、判题流和实时推送流稳定
- 等题目管理和判题主链路完整后，再统一考虑 DB 边界更合适

---

## 4. 负载感知分发设计结论

### 4.1 不推荐的方案

不建议：

- 网关直接挑某一台 Judger，然后把任务定向发给该节点

原因：

- 会削弱 MQ 的削峰价值
- 会提升网关与 Judger 的耦合
- 节点故障处理会更复杂
- 任务迁移与重试更麻烦

### 4.2 推荐方案

推荐：

- 网关只做“轻量路由决策”
- 路由结果是“投递到哪个逻辑队列”
- 不直接决定“哪台机器执行”

即：

1. NexusGate 读取 Redis 中的集群负载视图
2. 根据任务特征判断任务类别
3. 将任务推入对应 RabbitMQ 队列
4. 对应能力的 Judger 节点自行消费

### 4.3 方案收益

- 保持无状态网关设计
- 易于横向扩容
- 易于维护
- 易于做故障转移
- 更贴合现有 MQ 架构

---

## 5. 当前可扩展能力

在当前结构基础上，后续可以自然扩展：

- SSE 支持
- 批量订阅 / 比赛频道订阅
- 分布式限流
- gRPC 提交入口
- Prometheus / tracing / health check
- 多队列优先级调度
- EasyJudger 规则插件化
- 题型 DSL 化

---

## 6. 关于 gRPC 提交入口

`gRPC` 提交入口不是浏览器前端优先使用的能力，而是未来面向内部服务调用的扩展接口。

它的作用主要是：

- 供题目服务调用网关发起判题
- 供比赛服务批量重判
- 供后台管理服务触发判题
- 供后续微服务化后的内部 RPC 调用使用

当前阶段不建议优先做，原因：

- 现阶段核心问题不是服务间 RPC 协议
- 判题主链路、WebSocket 语义、集群监控、录题接口更重要

因此它应保留在“可扩展能力”里，而不是近期主线任务。

---

## 7. 当前推荐开发顺序

建议按以下顺序推进：

1. 完整 WebSocket 语义
2. 集群监控重构
3. 配置分层
4. 录题接口
5. 负载感知队列路由
6. 更完整测试
7. RabbitMQ 发布优化
8. JWT 鉴权
9. 持久化落库

---

## 8. 结论

当前 `NexusGate` 已经完成了一个可运行的判题网关 MVP：

- 标准提交入口可用
- 实时推送链路可用
- EasyJudger 可用
- 题型元数据约束已具备

下一阶段的重点不应是“继续堆功能点”，而应优先补齐：

- WebSocket 语义
- 集群监控可靠性
- 配置治理
- 录题接口

也就是先把“主链路工程质量”做起来，再扩功能边界。
