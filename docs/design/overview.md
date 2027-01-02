# 总体设计（Overview）

> 状态：草案 v0.1 · 维护人：A、B · 对应要求：Quiz0930b.pdf 编程任务
>
> 本文档先于代码与 AI 对话存在，满足大作业“编程任务需要先有整体设计，再与 AI 合作完成开发”的要求。
> 接口细节见 `interface.md`，文法细节见 `grammar.md`，测试细节见 `testplan.md`。

## 1. 目标

实现一个 C 语言子集的**前端**：Flex 词法分析 + Bison 语法分析。输出不是目标代码，而是一个**语法判定器**——对合法程序静默返回 0，对不合法程序给出定位准确的诊断并非零退出。

本任务不做语义分析、不做类型检查、不生成中间代码，这是 Quiz0930b 的明文范围（【E】节：“语法分析时，只需得到花括号构成的树结构即可，不需要处理这个树结构与类型之间的对应关系”）。

## 2. 覆盖范围（Quiz0930b 【A】~【J】逐条）

| 小节 | 要求内容 | 本组决定 | 承接人 |
| --- | --- | --- | --- |
| 【A】词法 | 标识符、空白、无注释、整数常量（十/八/十六进制 + 后缀组合）、十进制浮点、字符与字符串常量 | 全做 | A |
| 【B】类型 | 12 组基本类型（20 种拼写）+ 数组/指针/函数指针/枚举/结构体/联合体 | 全做；`basic_type` 按拼写枚举 20 条，**裸 `unsigned` 不接受** | B |
| 【C】cast 与 sizeof | `(int *)p`、`sizeof(int)`、`sizeof(int [3])`、`sizeof(int (*)[3])`、`sizeof(int (*)(int x))` | 全做，**包括抽象声明符里带参数名** | B |
| 【D】函数头与声明 | 普通/无名参数/返回指针/无参/函数指针/函数指针作参数/数组参数（共 11 种形态） | 全做；函数指针不能做函数头这条要在语义动作里拒绝 | B |
| 【E】初始化 | `{}` 初始化列表、尾逗号、嵌套、扁平 | 全做，只建花括号树 | B |
| 【F】结构体与联合体 | 声明、定义、匿名定义、在域定义时定义并使用 | 全做 | B |
| 【G】枚举 | `enum Color { RED, GREEN = 5, BLUE };` 与初始化 | 全做，枚举值收窄为 `INT_CONST` | B |
| 【H】表达式 | 下标/成员/后缀自增、前缀、cast、算术、移位、比较、相等、位运算、逻辑、赋值、逗号 | 全做 | B |
| 【I】语句 | 空语句、表达式语句、块、if/else、switch/case/default、while、do-while、for、break/continue/return | 全做 | B |
| 【J】程序 | 变量声明、结构体/联合体声明定义、函数声明与定义 | 全做 | B |

### 2.1 明确不做（并在测试中不出现）

| 不做项 | 理由 |
| --- | --- |
| 注释（`/* */`、`//`） | 【A】节明确“没有注释” |
| `typedef` | 未列出；不做反而消掉了 `(T)(x)` 的经典歧义 |
| 位域、变参 `...`、`goto`、标号语句 | 未列出 |
| 预处理指令（`#include` 等） | 输入是程序片段。**测试文件里绝不能写 `#include`**，`#` 是非法字符 |
| 三元运算符 `? :` | 【H】节未列出；实现需要在层次文法中插入一层，收益低 |
| 语义/类型检查/代码生成 | 超出 Quiz0930b 范围 |

### 2.2 主动放宽的两项（记为“宽松项”）

| 放宽项 | 理由（风险不对称） |
| --- | --- |
| 前缀 `!` 与 `~` | 【H】节未列，但 `if (!x)` 是极常见的写法。接受它的代价只是“多认一个运算符”，而拒绝它会可能导致助教的有效用例直接失败 |
| 浮点指数形式 `1e5`、`1.5e-3` | 【A】节说“十进制形式”，指数属于十进制浮点常规写法；接受成本一个正则分支 |

判断依据：这两项都不是“非法 C 构造”，助教把它们当作“不正确程序”用例出的可能性极低；反之若助教的有效用例里出现它们，拒绝就会直接丢分。

**但按宽松项对待**：不作为某条 L2 用例的唯一覆盖点，也不在提交说明里声称题目要求它们。若组内决定走严格口径，回退方式是——`!`/`~` 删 2 条一元规则与 2 条 `%prec`；浮点指数删正则里的指数分支。两处删除都不影响其他规则。

## 3. 文件结构

```
compiler/
  lexer.l            词法规则（A）
  parser.y           文法与 %token/%union 声明（B）
  driver.c           main：参数解析、--tokens 模式、调用 yyparse（A）
  Makefile           all / test / conflicts / clean（A）
  build/             生成物与可执行文件，不入库（.gitignore）
  tests/
    lex/             词法片段（不要求是完整程序）
    valid/           合法完整程序
    invalid/lex/     词法非法
    invalid/syn/     语法非法
    expected/        期望输出
    run_tests.py     测试驱动（A）
docs/design/         overview.md / interface.md / grammar.md / testplan.md
docs/ai-logs/        按岗位留存的 AI 对话记录（脱敏）
```

## 4. 模块边界与接口

| 边界 | 约定 | 详见 |
| --- | --- | --- |
| lexer → parser | token 名、`%union` 成员、位置信息传递方式 | `interface.md` §2~§4 |
| lexer/parser → driver | 错误计数全局量、退出码、诊断格式 | `interface.md` §5 |
| parser → 无 | 不建 AST、不做语义动作；唯一例外是 `function_definition` 的声明符形状检查 | `grammar.md` §4.4 |
| driver → 测试脚本 | `--tokens` 模式的确定性输出格式 | `testplan.md` §3 |

**关键点：`parser.y` 是唯一持有 `%token` 和 `%union` 的文件**，`lexer.l` 通过 `#include "parser.tab.h"` 取得它们，因此存在单向依赖 A ← B。该依赖必须在第 1 天解除（见 §6 里程碑 M1）。

## 5. 验收

以下四条全部满足才算“编程任务完成”：

| 编号 | 门禁 | 验证命令 |
| --- | --- | --- |
| G1 | 构建零错误。允许的警告仅限 Flex 生成代码内部 | `make` |
| G2 | **Bison 零冲突**（S/R 与 R/R 均为 0） | `make conflicts` |
| G3 | 测试全绿 | `make test` |
| G4 | 在 Linux 环境从零构建并跑通（助教环境） | WSL/容器内 `make clean && make test` |

G2 是硬性要求：“使用 Bison 语法分析器不应当产生冲突”。口径：**允许 `%expect 0` 作为硬门禁，禁止 `%expect 非零`**（后者是掩盖冲突），同时用 `-Werror=conflicts-sr -Werror=conflicts-rr` 让冲突直接变成构建失败。

G4 不能省——`bison` 生成的中间文件路径写法在 Windows 与 Linux 下不同，只在 Windows 验证过的 Makefile 经常在助教机器上失败。

## 6. 协作时序与里程碑

```
M1 接口冻结          A + B     %token/%union/位置/报错格式定稿，bison -d 能产出 parser.tab.h
M2 设计定稿          全组      四份文档可评审，未决项列明负责人
M3 lexer + L1 测试   A         --tokens 模式可用，词法用例全绿（不依赖 B 的 grammar）
M4 grammar           B         零冲突 + 合法程序用例通过
M5 联调              A + B     L2/L3 用例全绿，Linux 复验
```

M3 可以与 M4 并行：`--tokens` 模式只依赖 `parser.tab.h`，不依赖 `yyparse` 的逻辑。


## 7. 风险与对策

| 风险 | 等级 | 对策 | 负责人 |
| --- | --- | --- | --- |
| 函数指针/数组声明符的递归组合写错，导致大面积语法错误 | 高 | `grammar.md` §4 给出统一声明符方案；先写声明符并单独测通再加语句 | B |
| 表达式层把 cast 接在错误位置，`(int *)p` 无法作为表达式出现（v0.1 已犯） | 高 | `grammar.md` §5.1 规定 `binary` 基项必须是 `cast`；靠 `c_sizeof.c` / `e_init.c` 兜住 | B |
| 按“两套声明符 + any_declarator”写会得到 2 个 S/R 冲突（v0.1 已犯） | 高 | 采用 `grammar.md` §4.1 的统一声明符 + 类型名抽象声明符（实测 0 冲突） | B |
| 用独立 `function_declarator` 拒绝函数指针做函数头会引入 2 个冲突 | 中 | 改用语义动作的形状检查（`grammar.md` §4.4） | B |
| 21 个多字符运算符漏声明或多声明 | 中 | `interface.md` §2.3 的 21 项清单逐条核对 | A、B |
| `08`/`1uu`/`0x` 不加错误规则时会静默切成两个合法 token，测试归类出错 | 中 | `interface.md` §6.1 的三条错误规则 | A |
| 【E】第二个例子原题写作 `( char * ) values2[] = …`，非法 | 中 | 按 `char *values2[]` 处理并在提交说明中注明（`testplan.md` §5.4） | A |
| 悬空 else 冲突 | 中 | `%nonassoc THEN / ELSE` 两级声明（`grammar.md` §6） | B |
| `for` 初始化声明与语句产生冲突 | 中 | 【I】节禁止 `for` 内声明，直接收窄文法 | B |
| `case`/`enum` 常量取值放宽后与助教用例口径不一致 | 中 | 先按字面严格实现，宽松化只需改一行，记录在 `grammar.md` §9 | B |
| 裸 `unsigned`、`signed` 是否接受与助教口径不一致 | 低 | 按【B】字面拒绝，记录在 `grammar.md` §9 O6/O7 | B |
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
