# 总体设计（Overview）

> 状态：冻结版 v1.0 · 唯一维护人：A · 评审人：B
>
> 接口见 `interface.md`，文法见 `grammar.md`，测试见 `testplan.md`。v1.0 冻结协作与验收规则，代码进度见 §6。

## 1. 目标

使用 Flex 与 Bison 实现 C 子集语法判定器。普通模式合法程序返回 0，stdout 和 stderr 均为空。词法或语法错误返回 1，stderr 有诊断。参数错误、文件打不开或解析器资源耗尽返回 2。

【E】初始化列表采用纯语法识别，递归识别嵌套、扁平列表及尾逗号，不建 AST，不检查类型与初始化列表的对应关系。整个前端不做类型检查或代码生成。

## 2. 覆盖范围（Quiz0930b 【A】~【J】逐条）

| 小节 | 要求内容 | 本组决定 | 承接人 |
| --- | --- | --- | --- |
| 【A】词法 | 标识符、空白、无注释、整数常量（十/八/十六进制 + 后缀组合）、十进制浮点、字符与字符串常量 | 全做 | A |
| 【B】类型 | 14 组基本类型（20 种拼写）及数组、指针、函数指针、枚举、结构体、联合体 | `basic_type` 枚举 20 条，拒绝裸 `unsigned;` | B |
| 【C】cast 与 sizeof | `(int *)p`、`sizeof(int)`、`sizeof(int [3])`、`sizeof(int (*)[3])`、`sizeof(int (*)(int x))` | 全做，**包括抽象声明符里带参数名** | B |
| 【D】函数头与声明 | 共 12 种形态，见 `testplan.md` §5.3 | 函数定义必须检查声明符形状与外层参数具名性 | B |
| 【E】初始化 | 空列表、尾逗号、嵌套与扁平列表 | 纯语法识别，不建 AST | B |
| 【F】结构体与联合体 | 声明、定义、匿名定义、在域定义时定义并使用 | 全做 | B |
| 【G】枚举 | `enum Color { RED, GREEN = 5, BLUE };` 与初始化 | 全做，枚举值收窄为 `INT_CONST` | B |
| 【H】表达式 | 下标/成员/后缀自增、前缀、cast、算术、移位、比较、相等、位运算、逻辑、赋值、逗号 | 全做 | B |
| 【I】语句 | 空语句、表达式语句、块、if/else、switch/case/default、while、do-while、for、break/continue/return | 全做 | B |
| 【J】程序 | 变量声明、结构体/联合体声明定义、函数声明与定义 | 全做 | B |

### 2.1 明确不做

| 不做项 | 理由 |
| --- | --- |
| 注释（`/* */`、`//`） | 【A】节明确“没有注释” |
| `typedef` | 未列出；不做反而消掉了 `(T)(x)` 的经典歧义 |
| 位域、变参 `...`、`goto`、标号语句 | 未列出 |
| 预处理指令 | 合法输入禁止 `#include`。词法负例可单独验证 `#` 非法 |
| 三元运算符 `? :` | 【H】节未列出；实现需要在层次文法中插入一层，收益低 |
| 语义/类型检查/代码生成 | 超出 Quiz0930b 范围 |

### 2.2 冻结的扩展

支持前缀 `!`、`~` 和指数浮点（如 `1e5`、`1.5e-3`）。这些是组内扩展，不替代题面要求的覆盖。修改走 `interface.md` §8。

## 3. 文件与唯一维护人

| DRI | 独占修改与提交范围 |
| --- | --- |
| A | `compiler/lexer.l`、`compiler/driver.c`、`compiler/runtime.h`、`compiler/Makefile`、`compiler/tests/`、`docs/design/overview.md`、`docs/design/testplan.md`，负责 M5 集成与冒烟测试 |
| B | `compiler/parser.y`（含 `yyerror`）、`docs/design/interface.md`、`docs/design/grammar.md` |

禁止直接修改对方文件。接口变更由文件 DRI 修改并提交，另一方评审。所有生成物只写入 `compiler/build/`，不入库，不手工修改。测试输入与预期目录见 `testplan.md` §2。

## 4. 模块边界与接口

| 边界 | 约定 |
| --- | --- |
| B → A | `parser.y` 唯一定义 49 个正式命名 Token 和 `%union`，生成 `parser.tab.h`。A 不使用 `DeclInfo` |
| A → B | `runtime.h` 声明共享符号。lexer 提供 `yylex`、位置和词法值，driver 设置输入及错误计数初值 |
| 词法错误 | lexer 调用 driver 的 `report_lex_error` 后跳过。仅 driver 在 `--tokens` 下输出 `ILLEGAL`，parser 永远收不到该事件 |
| 语法错误 | B 负责 `yyerror`。正式函数头检查失败先调用 `yyerror` 后立即执行 `YYABORT;` |
| driver → 测试 | 退出码、双流和行列按 `interface.md` §4–5、`testplan.md` §3–4 验收 |

单一程序 `compiler/build/compiler` 链接真实的 parser、lexer 和 driver。`--tokens` 仅绕过解析执行，仍链接 Bison 提供的 `yylval` 和 `yyparse`。

## 5. 验收

在仓库根目录运行。工具为 GNU Make 4.3 或更新版本、Bison 3.8.2、Flex 2.6.4、C11 编译器。正式目录测试使用 Python 3 标准库。

| 编号 | 正式交付条件 | 命令 |
| --- | --- | --- |
| G1 | 完成编译与链接 | `make -C compiler all` |
| G2 | S/R 和 R/R 都为 0，保留 `%expect 0`，禁止掩盖冲突 | `make -C compiler conflicts` |
| G3 | 目录扫描的 L1–L3 全过，冒烟通过 | `make -C compiler test`、`make -C compiler smoke` |
| G4 | Linux 干净构建与复验 | 先执行 `make -C compiler clean`，再依次执行 G2、G1、G3 |

## 6. 协作时序与里程碑

| 阶段 | DRI | 放行条件 |
| --- | --- | --- |
| M1 接口冻结 | B | 固定 49 个 Token、语义值与运行时接口，零冲突生成头文件和解析器，A 提供真实扫描及驱动并验证链接和最小样例 |
| M2 设计核对 | A | 四份设计均为冻结版 v1.0，检查接口与验收约定一致 |
| M3 词法 | A | 完成【A】及目录扫描，L1 与词法负例通过 |
| M4 文法 | B | 替换空规则，完成【B】至【J】和函数头检查，零冲突，使用正式 lexer 运行语法用例 |
| M5 集成与冒烟 | A | 完整执行 G1–G4，按文件归属分派缺陷并复验 |

M1 只识别 `int`、标识符、无后缀整数、单字符和空白，提供定位与错误通道。`program: /* empty */ ;` 仅接受空 Token 流。此时 `test` 和 `smoke` 只验收骨架，不代表 G3 或函数头检查已通过。M3、M4 可并行编写，完整行为由 M5 验收。

## 7. 风险与对策

| 风险 | 等级 | 对策 | 负责人 |
| --- | --- | --- | --- |
| 函数指针/数组声明符的递归组合写错，导致大面积语法错误 | 高 | `grammar.md` §4 给出统一声明符方案；先写声明符并单独测通再加语句 | B |
| cast 不可达 | 高 | `grammar.md` §5.1 规定 `binary` 基项必须是 `cast`，以 `c_sizeof.c`、`e_init.c` 验证 | B |
| 两套声明符的归约冲突 | 高 | 采用 `grammar.md` §4.1 的统一声明符和类型名抽象声明符 | B |
| 用独立 `function_declarator` 拒绝函数指针做函数头会引入 2 个冲突 | 中 | 改用语义动作的形状检查（`grammar.md` §4.4） | B |
| 21 个多字符运算符漏声明或多声明 | 中 | B 对照 `interface.md` §2.3 检查声明，A 在 L1 验证词素 | B |
| `08`/`1uu`/`0x` 不加错误规则时会静默切成两个合法 token，测试归类出错 | 中 | `interface.md` §6.1 的三条错误规则 | A |
| 【E】第三条声明 `values2` 疑似排版有误 | 中 | 按 `char *values2[]` 处理并记录差异，见 `testplan.md` §5.4 | A |
| 悬空 else 冲突 | 中 | `%nonassoc THEN / ELSE` 两级声明（`grammar.md` §6） | B |
| `for` 初始化声明与语句产生冲突 | 中 | 【I】节禁止 `for` 内声明，直接收窄文法 | B |
| `case` 或枚举过度接受 | 中 | 按 `grammar.md` §9 O1/O2 验收正反例 | B |
| 裸 `unsigned`、`signed` 是否接受与助教口径不一致 | 低 | 拒绝裸 `unsigned`，`signed` 按标识符处理，见 `grammar.md` §9 O6/O7 | B |
| Windows CRLF 导致 `\r` 被判为非法字符 | 中 | 空白规则显式包含 `\r` | A |
| 只在本机验证，助教 Linux 环境构建失败 | 中 | 门禁 G4 | A |
| 测试只覆盖“应该通过”的用例，非法用例不足 | 高 | `testplan.md` §5 的对偶表强制配对 | A |

## 8. 提交清单（编程任务部分）

- [ ] `compiler/` 全部源码 + `Makefile` + `tests/` 测试用例与脚本
- [ ] `docs/design/` 四份设计文档（本文件、`interface.md`、`grammar.md`、`testplan.md`）
- [ ] `docs/ai-logs/` AI 对话记录，**已去除个人信息、密钥、登录凭据**
- [ ] 运行说明（如何构建、如何跑测试）——写在 `tests/run_tests.py` 顶部注释与 `Makefile` 注释中，不另建文档
- [ ] 证明部分材料由 C、D 负责汇总（必选题 + 自选一题）

提交方式：邮件发送至 `caoqinxiang@sjtu.edu.cn`，截止第 18 周周日。具体平台操作与环境核对由 C 负责。
