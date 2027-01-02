# CS2612 期末大作业四人分工

| 岗位 | 认领人 | 负责模块 | 具体任务 | 交付物 |
| --- | --- | --- | --- | --- |
| A | 待认领 | 词法、运行时、构建、测试与 M5 集成 | 唯一维护右列文件，负责诊断、退出码、目录扫描测试、Linux 复验及冒烟测试。接口变更由文件 DRI 修改并提交，另一方评审，禁止直接修改对方文件。 | `compiler/lexer.l`、`compiler/driver.c`、`compiler/runtime.h`、`compiler/Makefile`、`compiler/tests/`、`docs/design/overview.md`、`docs/design/testplan.md` |
| B | 待认领 | 语法及接口 | 唯一维护右列文件，负责 49 个命名 Token、声明符与函数头检查、语法诊断及 Bison 零冲突。接口变更遵守同一 DRI 评审规则。 | `compiler/parser.y`（含 `yyerror`）、`docs/design/interface.md`、`docs/design/grammar.md` |
| C | 待认领 | 必选题与提交协调 | 完成单链表求和证明，核对 OnlineVerifier 环境和提交要求，汇总全组提交材料 | 单链表求和证明、验证结果、平台操作说明、全组提交清单 |
| D | 待认领 | 选做题证明 | 从四道选做题中自选一题，确定循环不变量，证明初始化、每步更新及退出时的结论 | 所选题目的证明、不变量及推导说明、平台验证结果 |
