# 测试方案（Test Plan）

> 状态：冻结版 v1.0 · 唯一维护人：A · 评审人：B
>
> A 独占维护 `compiler/tests/`，负责 M5 集成与冒烟。任何人不得直接修改对方文件。接口变更由文件 DRI 修改并提交，另一方评审。

## 1. 正式三层测试

| 层 | 输入（相对 `compiler/tests/`） | 模式 | 判定 |
| --- | --- | --- | --- |
| L1 | `lex/*.c` | `--tokens` | 退出 0，stderr 为空，stdout 与 `expected/lex/<同名>.out` 一致 |
| L2 | `valid/*.c` | 普通 | 退出 0，stdout 和 stderr 为空 |
| L3 词法 | `invalid/lex/*.c` | `--tokens` | 退出 1，核对诊断行号和完整 Token 输出，含 `ILLEGAL` |
| L3 语法 | `invalid/syn/*.c` | 普通 | 退出 1，stdout 为空，stderr 恰好一条语法诊断 |

L3 词法独立跑扫描，避免跳过错误片段后引发的语法诊断改变断言。另用普通模式冒烟验证存在词法错误时程序返回 1。参数错误、文件打不开、解析器资源耗尽均返回 2，绝不能当作 L3 通过。

## 2. 目录与命名

```
compiler/tests/
  lex/       a_int_dec.c  a_int_hex.c  a_int_suffix.c  a_float.c  a_char.c  a_string.c  a_ident.c  a_op.c
  valid/     b_types.c  c_sizeof.c  d_func.c  e_init.c  f_struct.c  g_enum.c  h_expr.c  i_stmt.c  j_program.c
  invalid/
    lex/     l_int_bad.c  l_char_bad.c  l_string_bad.c  l_escape_bad.c  l_char_illegal.c
    syn/     s_decl.c  s_brace.c  s_stmt.c  s_expr.c  s_func.c  s_init.c  s_float.c
  expected/
    lex/          <同名>.out
    invalid_lex/  <同名>.out  <同名>.err
    invalid_syn/  <同名>.err
  run_tests.py
```

正式测试脚本按以上四个输入目录扫描 `*.c`，按文件名排序，以相对路径标识用例。预期文件保留输入的文件主名，更换扩展名。文本使用 UTF-8、LF，CRLF 专项输入例外。缺少对应预期、孤立预期或必测目录没有用例均失败。

合法用例禁止预处理指令、注释和 `typedef`。`#include` 只允许出现在验证非法 `#` 的词法负例。L2 和语法负例必须构成完整翻译单元，语句、表达式片段放入函数体。

## 3. L1 输出格式（必须严格一致）

`--tokens` 每行输出一个 token，**不回显 EOF**：

```
<行>:<列> <KIND> "<RAW>"[ <VALUE>]
```

| 字段 | 规则 |
| --- | --- |
| `<行>` `<列>` | token 起点，均从 1 开始 |
| `<KIND>` | 多字符 token 用 `interface.md` §2 的名字（`INT_CONST`、`ARROW`…）；单字符 token 写成带单引号的形式，如 `'='`、`'('` |
| `"<RAW>"` | 原始词素，按 C 字符串字面量风格转义：`"` → `\"`、`\` → `\\`、换行 → `\n`、制表 → `\t`、回车 → `\r` |
| `<VALUE>` | 仅 `INT_CONST`（十进制整数）与 `FLOAT_CONST`（`%.17g`）输出 |

示例（源码 `int x = 0x2A;`）：

```
1:1 INT "int"
1:5 ID "x"
1:7 '=' "="
1:9 INT_CONST "0x2A" 42
1:13 ';' ";"
```

非法词素由 driver 仅在 `--tokens` 模式下输出一行 `ILLEGAL`，stderr 同时给出诊断，退出码为 1。`ILLEGAL` 不属于 49 个正式命名 Token。示例：

```
2:5 ILLEGAL "@"
```

测试同时核对 stdout、stderr 和退出码。EOF 不打印，空输入的词法模式返回 0 且双流为空。

## 4. L3 期望文件格式

`expected/invalid_lex/` 的 `.out` 按 §3 记录全部词法输出。两个负例目录的 `.err` 均按下列结构记录退出码和诊断行号，示例为两处词法错误。

```
exit 1
error_at 3
error_at 7
```

`.err` 首行固定为 `exit 1`，随后每行 `error_at <正整数>`。按 `:(\d+):(\d+): error:` 提取 stderr 行号并依序比较，数量必须一致。词法错误至少一条，语法错误恰好一条。

## 5. 对偶用例表（核心交付物）

### 5.1 词法层（`invalid/lex/`）

| 合法 | 非法 | 考点 |
| --- | --- | --- |
| `int a = 017;` | `int a = 08;` | 八进制不允许 8/9 |
| `int a = 0x2A;` | `int a = 0x;` | 十六进制无数字 |
| `1u` `1L` `1ll` `1UL` `1lu` `0x2ALL` | `1uu` `1lll` `1lL` | 后缀不得重复 |
| `1.5` `.5` `1.` `1.5f` `1.f` | `1.5.5` → 归语法层 | 浮点后接点；`1.f` 整体是一个浮点 |
| `"abc"` `""` | `"abc` | 未闭合字符串（空串必须判为合法） |
| `'a'` `'\n'` | `''` `'ab'` | 字符常量非空且单字符 |
| `'\''` `'\\'` `'\t'` | `'\q'` | 非法转义 |
| `_x` `x1` `Int` `IF` | `1abc` → 归语法层 | 大小写敏感：`Int`/`IF` 是标识符，合法 |
| `x = 1;` | `x @ 1;` | 非法字符 |
| （无合法对应） | `#include` | 预处理指令不支持 |

补测 `0x2Auu`、`08u` 各为一个错误片段。按 `interface.md` §6.1 人工推导预期，不能用现有实现的输出覆盖预期。

`1.5.5` 与 `1abc` 分别切为两个浮点数、整数与标识符。在 `invalid/syn/` 中用 `int x = 1.5.5;`、`int x = 1abc;` 分别测试。

### 5.2 语法层（`invalid/syn/`）

| 合法 | 非法 | 考点 |
| --- | --- | --- |
| `int x = 1;` | `int x = ;` | 初始化缺表达式 |
| `int a[3];` | `int a[3;` | 括号不匹配 |
| `int f(int x) { return x; }` | `int f(int x)` | 函数定义缺函数体（也不是合法声明，缺分号） |
| `if (x) y = 1; else y = 2;` | `else y = 2;` | 孤立 else |
| `struct S { int x; };` | `struct S { int x }` | 结构体域缺分号 |
| `for (i = 0; i < 3; i++) s;` | `for (int i = 0; i < 3; i++) s;` | 【I】禁止 for 内声明 |
| `sizeof(int)` | `sizeof(int` | 缺右括号 |
| `(int *)p` | `(int *)` | 强制类型转换缺操作数 |
| `case 1:` / `case A:` | `case x + 1:` | case 只接常数与标识符 |
| `switch (x) { default: ; }` | `switch x { }` | switch 缺括号 |
| `a[0]` | `a[]` | 下标缺表达式（与声明中的 `[]` 区分） |
| `p->x` | `p.` | 成员访问缺标识符 |
| `int (*fp)(int);` | `int (*fp)(int)` | 声明缺分号 |
| `int apply(int (*cb)(int), int y);` | `int apply(int (*cb)(int, int y);` | 参数表括号错配 |
| `int f(int x) { return x; }` | `int (*fp)(int x) { }` | 【D】明文规定函数指针不能做函数头（依赖 `grammar.md` §4.4 的形状检查） |
| `int (*fp)(int x);` | `int x { }` | 普通变量不能带函数体 |
| `int add(int, int);` | `int add(int, int) { return 0; }` | 外层无名参数只允许声明 |
| `int apply(int (*)(int), int);` | `int apply(int (*)(int), int) { return 0; }` | 禁止无名参数函数定义 |
| `int apply(int (*callback)(int), int y) { return 0; }` | `int apply(int (*)(int), int y) { return 0; }` | 只检查外层参数是否具名，内层可以无名 |
| `unsigned int x;` | `unsigned x;` | 裸 unsigned 不能作类型 |
| `int;` | `unsigned;` | 声明符可省，类型仍须合法 |
| `*p->ptr` 合法 | — | 优先级考点，放 L2 |

### 5.3 L2 合法用例的覆盖下限

| 用例 | 必含内容 |
| --- | --- |
| `b_types.c` | 【B】20 种基本类型拼写各至少一次（不含裸 `unsigned`，见 `grammar.md` §9 O7） |
| `c_sizeof.c` | 【C】5 个例子全部原样出现 |
| `d_func.c` | 【D】全部 12 种声明形态及 §5.2 的合法函数定义 |
| `e_init.c` | 【E】六条声明 + `{}` 空初始化 + 尾逗号，第三条按 §5.4 的形式写 |
| `f_struct.c` | 【F】结构体声明、定义、匿名、域内定义；联合体同上 |
| `g_enum.c` | 【G】两个例子 |
| `h_expr.c` | 【H】12 类表达式各至少一次，含 `*p->ptr`、`a.b.c`、`f(x)(y)`、深层 cast |
| `i_stmt.c` | 【I】全部语句形态，含空语句、嵌套块、`for (;;)`、`do … while` |
| `j_program.c` | 一个综合程序：声明 + 定义 + 多个函数 + 相互调用 |

`d_func.c` 必须逐条出现以下 12 种形态。

1. `int add(int x, int y);`
2. `int add(int, int);`
3. `int *get(int i);`
4. `int f();`
5. `int g(void);`
6. `int (*fp)(int x);`
7. `int apply(int (*callback)(int x), int y);`
8. `int apply(int (*callback)(int), int y);`
9. `int apply(int (*)(int), int);`
10. `int sum(int a[10]);`
11. `int sum(int a[], int n);`
12. `int sum_rows(int (*a)[3], int n);`

### 5.4 【E】第三条声明的核对

原题写作

```c
( char * ) values2[] = {( char * ) 0, ( char * ) values2};
```

这不是合法的 C 声明（cast 后面不能再接 `values2[] =`），**按 `char *values2[] = {(char *)0, (char *)values2};` 处理**，并在提交说明里注明“原题目录此处疑为排版笔误”。不要把原样文本放进合法用例，否则用例集本身是错的。

若助教另有说明，按 `interface.md` §8 变更。

## 6. 运行方式

所有命令从仓库根目录执行，生成物仅写入 `compiler/build/`。

| 命令 | M1 | 正式验收 |
| --- | --- | --- |
| `make -C compiler conflicts` | 检查空规则及生成头文件 | 完整文法 S/R、R/R 均为 0 |
| `make -C compiler all` | 链接实际 driver、lexer、parser | 构建完整程序 |
| `make -C compiler smoke` | 检查 §3 样例中十六进制值与位置，普通模式 `@` 返回 1、有诊断且 stdout 为空 | 加入合法程序静默成功及非法函数头失败 |
| `make -C compiler test` | 包含冒烟，再核对 `@` 的 `ILLEGAL` 输出与两种模式的诊断 | 接入 `tests/run_tests.py` 扫描 L1–L3，执行 §5 的用例 |

M1 保留空起始规则，不以非空合法程序或函数头正反例作为本阶段通过依据。M3 接入目录扫描时只用 Python 标准库，从脚本所在位置解析路径，禁止自动覆盖预期文件。

## 7. 断言口径

| 不检查 | 原因 |
| --- | --- |
| 错误消息的具体措辞 | `%define parse.error verbose` 的文本随 Bison 版本变化 |
| 语法错误的具体列号 | 只校验行号，列号在不同恢复策略下会漂 |
| 内存泄漏 | 本项目不做语义分析，进程结束即回收；不以 sanitizer 结果作为门禁 |

| 必须检查 | 原因 |
| --- | --- |
| 合法程序退出码为 0 且无输出 | 最基本的判定能力 |
| 非法程序退出码恰为 1 | 区分非法输入与参数、环境或资源错误 |
| 报错行号 | 定位准确性，也是“测试用例质量”的体现 |
| L1 的 token 种类、行列、原始词素、常量数值 | 抓最长匹配、进制解码、后缀组合的 bug |

## 8. 维护约定

1. 新增词法特性 → 先加 `lex/` 用例与期望输出，再改 `lexer.l`。顺序颠倒会导致测试迁就实现。
2. 对偶用例只变更一个目标语法点，例外须在用例评审时说明。
3. 用例目录里不放“临时调试文件”，调试产物写 `compiler/build/`。
4. 每次提交前执行当前阶段对应的检查，M5 由 A 在 Linux 上从干净目录复验 G1–G4。
