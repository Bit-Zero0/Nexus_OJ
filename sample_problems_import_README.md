# Sample Problems Import

用于测试“多题导入”的样例文件：

- [sample_problems_import.json](/home/fmy/Nexus_OJ/sample_problems_import.json)

覆盖维度：

- ACM
- Functional
- EasyJudge
- SPJ
- 浮点误差 Validator
- 无序集合 Validator
- 按语言资源限制
- 单选题 / 多选题 / 判断题

## 导入方式

进入前端：

- `/admin/problems`

点击：

- `多题导入`

然后：

1. 直接粘贴 `sample_problems_import.json` 内容
2. 或选择该 JSON 文件上传

## 注意

- `EasyJudge` 题目不走队列
- `SPJ` 题目已内置一份最小 C++ SPJ 模板
- 每题测试用例数量都控制在 10 个以内
