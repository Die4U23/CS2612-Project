# CS2612 期末大作业

四人小组协作目录，包含编译器前端和程序证明两部分。四个岗位均待认领，证明选做题尚未确定。

## 认领分工

在[四人分工表](docs/roles.md)中将对应岗位的“待认领”改为组内称呼。认领 D 岗位的同学从下列四题中自选一题。

- [ ] [最大子数组和](https://onlineverifier.qua.codes/problems/QCP-TYEN-9HE4)
- [ ] [盛水最多的容器](https://onlineverifier.qua.codes/problems/QCP-E3ZZ-2CWJ)
- [ ] [批量区间操作后的数组](https://onlineverifier.qua.codes/problems/QCP-6DGP-6454)
- [ ] [最长合法括号子序列](https://onlineverifier.qua.codes/problems/QCP-W5FS-PMPY)

## 文件放在哪里

| 路径 | 用途 |
| --- | --- |
| `compiler/` | Flex 词法分析器、Bison 语法分析器和构建脚本 |
| `compiler/tests/` | 合法与非法输入、预期结果和测试脚本 |
| `verification/required/` | [单链表求和](https://onlineverifier.qua.codes/problems/QCP-HKW4-Y43A)的证明和验证结果 |
| `verification/optional/` | 小组选定题目的证明和验证结果 |
| `docs/design/` | 编译器整体设计、接口约定、循环不变量和关键证明步骤 |
| `docs/ai-logs/` | 按岗位整理并去除隐私和凭据后的 AI 对话记录 |

## 协作顺序

A、B 先确定整体设计和 Token 接口，C、D 先确定循环不变量和关键证明步骤。将方案存入 `docs/design/` 后，再与 AI 协作实现或补全证明。保留相关对话，提交前检查记录中是否含有个人信息、密钥或登录凭据。

[课程主页](https://jhc.sjtu.edu.cn/public/courses/CS2612/) · [大作业要求](https://jhc.sjtu.edu.cn/public/courses/CS2612/Projects.pdf) · [编程题](https://jhc.sjtu.edu.cn/public/courses/CS2612/Quiz0930b.pdf) · [证明提交说明](https://onlineverifier.qua.codes/problems/QCP-9HPG-4P94)
