# 测试方案（Test Plan）

> 状态：草案 v0.1 · 维护人：A · 评审人：B
>
> Quiz0930b：评分同时看源代码与测试用例，且“测试用例根据能否分辨不正确的程序评分”。因此**测试用例是独立交付物，不是代码的附属品**：每条合法用例都应有对应的非法用例，成对设计。

## 1. 三层测试

| 层 | 对象 | 依赖 | 判定 |
| --- | --- | --- | --- |
| L1 token 级 | `tests/lex/*.c` | 仅 `--tokens` 模式，**不依赖 B 的 grammar** | 输出与 `expected/*.out` 逐行一致 |
| L2 合法整程序 | `tests/valid/*.c` | 完整二进制 | 退出码 0，stdout/stderr 为空 |
| L3 非法程序 | `tests/invalid/lex/*.c`、`tests/invalid/syn/*.c` | 完整二进制 | 退出码非 0，且报错行号落点正确 |

分层的意义：L1 让 A 在 B 完成文法前就能把词法质量锁死；L3 是拿分重点，必须同时覆盖词法层与语法层。

## 2. 目录与命名

```
compiler/tests/
  lex/       a_int_dec.c  a_int_hex.c  a_int_suffix.c  a_float.c  a_char.c  a_string.c  a_ident.c  a_op.c
  valid/     b_types.c  c_sizeof.c  d_func.c  e_init.c  f_struct.c  g_enum.c  h_expr.c  i_stmt.c  j_program.c
  invalid/
    lex/     l_int_bad.c  l_float_bad.c  l_char_bad.c  l_string_bad.c  l_escape_bad.c  l_char_illegal.c
    syn/     s_decl.c  s_brace.c  s_stmt.c  s_expr.c  s_func.c  s_init.c
  expected/  <同名>.out          # 与 lex/、invalid/ 下的源文件一一对应
  run_tests.py
```

命名规则：`lex/` 与 `valid/` 用【A】~【J】小节字母作前缀；`invalid/lex/` 用 `l_`，`invalid/syn/` 用 `s_`。文件名即用例 ID，测试报告里直接打印文件名。

**绝对禁止**在测试源码里写 `#include`、注释、`typedef`——`#` 是非法字符，注释在本任务中不存在，写进去会让“合法用例”变成非法。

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

非法字符同样输出一行，`KIND` 记为 `ILLEGAL`，并在 stderr 打出诊断；`--tokens` 模式同样累计错误、退出码非 0。示例：

```
2:5 ILLEGAL "@"
```

这样 L1 用例能同时断言“数值是否解对”和“非法字符是否被识别”，而不需要解析 stderr。

## 4. L3 期望文件格式

只断言退出码与报错**行号**，不断言措辞（措辞会随 `%define parse.error verbose` 的版本变化，脆弱的断言会让测试长期假红）：

```
exit 1
error_at 3
error_at 7
```

`run_tests.py` 从 stderr 提取所有匹配 `:(\d+):(\d+): error:` 的行号，要求与 `error_at` 列表在**数量与顺序上一致**。词法错误可多条，语法错误只有一条（语法错误立即中止，见 `interface.md` §5.2）。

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

**这张表依赖 `interface.md` §6.1 的三条错误规则**。不写那三条规则时，`08`、`1uu`、`0x` 都会被静默切成两个合法 token（实测：`08`→`INT_CONST "0"`+`INT_CONST "8"`，`1uu`→`INT_CONST "1u"`+`ID "u"`，`0x`→`INT_CONST "0"`+`ID "x"`），于是它们变成语法错误，本表的前三行归类就错了。加规则之前先跑 `--tokens` 确认，把实际切分写进对应的期望文件。

`1.5.5` 与 `1abc` 属于“合法 token 序列、整体非法程序”，按最长匹配分别切成 `FLOAT_CONST "1.5"` + `FLOAT_CONST ".5"` 与 `INT_CONST "1"` + `ID "abc"`，因此**不是词法错误而是语法错误**，放进 `invalid/syn/`。写用例前先用 `--tokens` 看一眼实际切分，别凭直觉归类。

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
| `*p->ptr` 合法 | — | 优先级考点，放 L2 而非 L3 |

### 5.3 L2 合法用例的覆盖下限

| 用例 | 必含内容 |
| --- | --- |
| `b_types.c` | 【B】20 种基本类型拼写各至少一次（不含裸 `unsigned`，见 `grammar.md` §9 O7） |
| `c_sizeof.c` | 【C】5 个例子全部原样出现 |
| `d_func.c` | 【D】全部 11 种形态，逐条列出见下表 |
| `e_init.c` | 【E】5 个例子 + `{}` 空初始化 + 尾逗号，第二个例子按 §5.4 的形式写 |
| `f_struct.c` | 【F】结构体声明、定义、匿名、域内定义；联合体同上 |
| `g_enum.c` | 【G】两个例子 |
| `h_expr.c` | 【H】12 类表达式各至少一次，含 `*p->ptr`、`a.b.c`、`f(x)(y)`、深层 cast |
| `i_stmt.c` | 【I】全部语句形态，含空语句、嵌套块、`for (;;)`、`do … while` |
| `j_program.c` | 一个综合程序：声明 + 定义 + 多个函数 + 相互调用 |

`d_func.c` 必须逐条出现（【D】的 8 个条目里有多条包含多个形态，共 11 种）：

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
11. `int sum_rows(int (*a)[3], int n);`

### 5.4 【E】第二个例子的核对

原题目录写作：

```c
( char * ) values2[] = {( char * ) 0, ( char * ) values2};
```

这不是合法的 C 声明（cast 后面不能再接 `values2[] =`），**按 `char *values2[] = {(char *)0, (char *)values2};` 处理**，并在提交说明里注明“原题目录此处疑为排版笔误”。不要把原样文本放进合法用例，否则用例集本身是错的。

若后续确认助教坚持原样文本，则这一行不能作为 L2 用例，需要重新与助教核对——记在 `overview.md` 的风险表里。

## 6. 运行方式

```bash
python compiler/tests/run_tests.py          # 全部
python compiler/tests/run_tests.py lex      # 只跑 L1
python compiler/tests/run_tests.py -v       # 打印每条用例的比对差异
```

以及 `make test`（等价于上面的全量调用）。脚本只用 Python 标准库，Windows 与 Linux 行为一致；路径一律用 `pathlib`，不手拼分隔符。

`--update` 只用于**新增用例时生成初稿**，生成后必须人工逐行核对再提交。禁止用它把失败的基线“刷绿”——那等于自己改考卷。

## 7. 断言口径

| 不检查 | 原因 |
| --- | --- |
| 错误消息的具体措辞 | `%define parse.error verbose` 的文本随 Bison 版本变化 |
| 语法错误的具体列号 | 只校验行号，列号在不同恢复策略下会漂 |
| 多错误场景下的语法错误条数 | 语法错误立即中止，条数恒为 1 |
| 内存泄漏 | 本项目不做语义分析，进程结束即回收；不以 sanitizer 结果作为门禁 |

| 必须检查 | 原因 |
| --- | --- |
| 合法程序退出码为 0 且无输出 | 最基本的判定能力 |
| 非法程序退出码非 0 | 分辨能力 |
| 报错行号 | 定位准确性，也是“测试用例质量”的体现 |
| L1 的 token 种类、行列、原始词素、常量数值 | 抓最长匹配、进制解码、后缀组合的 bug |

## 8. 维护约定

1. 新增词法特性 → 先加 `lex/` 用例与期望输出，再改 `lexer.l`。顺序颠倒会导致测试迁就实现。
2. 每组对偶用例里，合法与非法源文件尽量只差一处（`int a[3];` 对 `int a[3;`），这样失败时能直接定位。
3. 用例目录里不放“临时调试文件”，调试产物写 `compiler/build/`。
4. 每次提交前跑一遍 Linux 复验（门禁 G4），避免 CRLF 与路径分隔符问题在助教环境才暴露。
