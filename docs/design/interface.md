# 接口约定（Interface）

> 状态：冻结版 v1.0 · 唯一维护人：B · 评审人：A
>
> B 维护 `parser.y`（含 `yyerror`）和本文档，A 维护 `runtime.h`、`lexer.l` 及 `driver.c`。各文件只允许 DRI 修改并提交，另一方评审。

## 1. 编译管线与运行模式

```
source.c ──lexer.l──> token 流 ──parser.y──> 语法判定 ──> 退出码
                            │
                            └── driver.c 也支持绕过 parser，直接打印 token 流（--tokens）
```

正式程序为 `compiler/build/compiler`，以下参数均相对于仓库根目录。

| 参数 | 行为 | 用途 |
| --- | --- | --- |
| `FILE` | 调用 `yyparse()`，合法时返回 0 且双流为空 | 整程序测试 |
| `--tokens FILE` | driver 循环调用 `yylex()`，逐行输出，不调用 `yyparse()` | 词法测试 |

`--tokens` 不执行文法，但链接仍需要 Bison 对象提供 `yylval`、`yyparse` 和 `yyerror`。A 通过 `#include "parser.tab.h"` 读取生成声明。B 通过 `runtime.h` 使用 A 的扫描入口和全局量。M1 的空规则不提供正式语法识别。

## 2. 正式 Token 清单

命名规则：关键字与字面量用大写名字；**单字符运算符一律用 Bison 的字符字面量**（如 `'+'`、`'['`），不声明 `%token`；仅多字符运算符需要命名。

M1 声明全部接口，扫描范围见 `overview.md` §6。下列完整词法行为由 M3 验收。

### 2.1 关键字（23 个）

| 分组 | token |
| --- | --- |
| 基本类型 | `VOID` `CHAR` `SHORT` `INT` `LONG` `UNSIGNED` `FLOAT` `DOUBLE` |
| 复合类型 | `STRUCT` `UNION` `ENUM` |
| 运算符关键字 | `SIZEOF` |
| 语句 | `IF` `ELSE` `SWITCH` `CASE` `DEFAULT` `WHILE` `DO` `FOR` `BREAK` `CONTINUE` `RETURN` |

说明：`signed` **不作关键字**——【B】节声明“以下是全部基本类型”且未包含它，故按标识符处理。`Int`、`IF` 同理（大小写敏感，标识符）。

### 2.2 字面量与标识符（5 个）

| token | 匹配内容 | `%union` 成员 |
| --- | --- | --- |
| `ID` | 字母或下划线开头，后接字母/数字/下划线 | `str`（标识符名） |
| `INT_CONST` | 十进制 / `0` 开头八进制 / `0x`,`0X` 十六进制，后缀见 §6 | `int_val` |
| `FLOAT_CONST` | `1.5`、`.5`、`1.`，可带指数，可带 `f/F/l/L` 后缀 | `float_val` |
| `CHAR_CONST` | `'a'`、`'\n'` | `str`（原始词素，含引号） |
| `STRING_CONST` | `"..."`，允许空串 | `str`（原始词素，含引号） |

Bison 中一个 token 只能有一个语义值类型，所以常量**不重复保存原始文本**：`--tokens` 模式打印词素时直接用 Flex 的 `yytext`，不经过 `yylval`。

### 2.3 多字符运算符（21 个）

| token | 词素 | token | 词素 |
| --- | --- | --- | --- |
| `ARROW` | `->` | `ANDAND` | `&&` |
| `INC` | `++` | `OROR` | `\|\|` |
| `DEC` | `--` | `MUL_ASSIGN` | `*=` |
| `SHL` | `<<` | `DIV_ASSIGN` | `/=` |
| `SHR` | `>>` | `MOD_ASSIGN` | `%=` |
| `LE` | `<=` | `ADD_ASSIGN` | `+=` |
| `GE` | `>=` | `SUB_ASSIGN` | `-=` |
| `EQ` | `==` | `SHL_ASSIGN` | `<<=` |
| `NE` | `!=` | `SHR_ASSIGN` | `>>=` |
| `AND_ASSIGN` | `&=` | `XOR_ASSIGN` | `^=` |
| `OR_ASSIGN` | `\|=` | | |

### 2.4 单字符（不声明 %token，B 直接用字符字面量）

`+ - * / % < > = & ^ | ! ~` `[ ] ( ) { } ; , . :`

**B 自检**：`%token` 恰好 49 个命名 Token（23 + 5 + 21）。单字符直接返回字符码，EOF 返回 0。优先级标记不交给 lexer。`ILLEGAL` 只在 driver 输出中出现，禁止声明或返回这个 Token。

## 3. `%union` 与数据通道

```c
%code requires {
    typedef struct {
        int shape;
        int params_named;
    } DeclInfo;
}

%union {
    long long int_val;
    double float_val;
    char *str;
    DeclInfo decl;
}
```

- `decl` 只供 B 的声明符归约使用，A 不读取也不写入。形状和参数具名判定见 `grammar.md` §4.4。
- **解析器为全局（非纯）模式**：不启用 `%define api.pure`，`lexer.l` 也不需要 `%option bison-bridge`。`yylval` 由 Bison 生成，flex 直接赋值。这是本项目最简单的组合，避免传参签名不一致。
- **`str` 只承载 `ID`、`CHAR_CONST`、`STRING_CONST`**：`lexer.l` 用 `malloc` 复制 `yytext`，生命周期到进程结束（本项目不做语义分析，退出即回收；因此不以 sanitizer 结果作门禁）。
- **`int_val` / `float_val` 的存在意义是测试**：`017` 必须解成 15、`0x2ALL` 必须解成 42。这让 L1 测试可以直接断言数值，抓出进制与后缀解析的 bug。`float_val` 一律按 `double` 存（`f` 后缀也不降精度）。
- **`--tokens` 的打印不在 `lexer.l` 里**：`lexer.l` 只负责产出 token 与语义值，打印由 `driver.c` 的 `print_token(kind)` 完成，`g_tokens_mode` 也定义在 `driver.c`。这样词法规则与输出格式解耦，改格式不动规则。

## 4. 运行时与位置信息

唯一公共声明文件为 `compiler/runtime.h`，不使用 `%locations` 或 `%option yylineno`。

| 符号 | 定义与权限 |
| --- | --- |
| `g_tok_line`、`g_tok_col` | lexer.l 写，driver 和 yyerror 读，均从 1 开始 |
| `g_filename`、`g_tokens_mode` | driver.c 在扫描前写文件名和 0/1，诊断读取文件名，driver 读取模式 |
| `g_errors` | driver.c 定义并清零，report_lex_error 和 yyerror 每次各自加一，main 读取 |
| `yyin`、`yytext` | Flex 定义。driver 指定输入流，lexer 读取。lexer 更新原始词素，driver 在下次扫描前读取 |
| `yylex`、`yyparse` | lexer.l 提供扫描，parser.y 生成解析入口 |
| `report_lex_error`、`yyerror` | 分别由 driver.c、parser.y 定义 |

lexer 的 `YY_USER_ACTION` 在每条规则（含空白和错误）执行前记下起点，再按词素推进。列以字节计，Tab 占一列，LF 换行并复位到第 1 列，CRLF 只换一行，单独 CR 作为一字节空白。EOF 记录下一待扫描位置。L1 覆盖跨行和 CRLF。

## 5. 错误处理与退出码

### 5.1 词法错误：报告后跳过，继续扫描

遇到非法字符、未闭合引号、非法转义、非法后缀或进制错误时，`lexer.l` 对整个错误片段调用一次：

```c
void report_lex_error(int line, int col, const char *raw, const char *msg);
```

`driver.c` 在调用期间使用原始词素，向 stderr 写一条诊断，递增 `g_errors` 一次。仅当 `g_tokens_mode == 1` 时，它还向 stdout 写一行 `ILLEGAL`（见 `testplan.md` §3）。lexer 跳过片段继续扫描，不重复打印或计数，不返回错误 Token。

### 5.2 语法错误

`parser.y` 中的 `yyerror(const char *msg)` 按 §5.4 写 stderr 并递增 `g_errors`。不做语法恢复。正式文法在函数头检查失败时调用 `yyerror("invalid function header");` 后立即执行 `YYABORT;`，不得继续解析函数体。

### 5.3 退出码

| 退出码 | 条件 | 输出 |
| --- | --- | --- |
| 0 | 扫描无错，普通模式还要求解析成功 | 普通模式双流为空，词法模式仅 stdout 输出 Token |
| 1 | 词法或语法错误 | stderr 有诊断，普通模式 stdout 为空 |
| 2 | 参数错误、文件打不开、解析器资源耗尽 | stderr 报告原因，不作为非法程序通过 |

driver 先处理参数及文件错误。普通模式优先保留 `yyparse() == 2`，即使错误计数非零也返回 2。其他情况按解析失败或 `g_errors != 0` 返回 1，否则返回 0。词法模式不调用解析器。

### 5.4 消息格式（测试会断言，不要随意改动）

```
文件:行:列: error: 说明
```

L3 要求退出码恰为 1，错误行号的顺序和数量匹配。忽略说明文字，不锚定文件名前缀，以兼容 Windows 盘符。

因此统一规定：**测试只做 `:(\d+):(\d+): error:` 的行内提取**，不匹配文件名部分（见 `testplan.md` §4）。说明文字用英文，避免终端编码问题。

## 6. 常量词法细则（A 实现、B 依赖）

### 6.1 整数

| 项 | 规则 |
| --- | --- |
| 十进制 | `[1-9][0-9]*` |
| 八进制 | `0[0-7]*`（`0` 单独合法；`08`、`09` 非法） |
| 十六进制 | `0[xX][0-9a-fA-F]+`（`0x` 后无数字非法） |
| 后缀 | 可选一个 `u/U` 和一个长度后缀 `l/L/ll/LL`，两部分顺序不限。双字母长度后缀必须同大小写 |
| 禁止 | `1uu`、`1lll`、`1lL` 等重复后缀 |

后缀必须写成显式枚举，不能用 `[uUlL]{0,3}` 之类的宽松写法，否则会错误接受 `1uu`——那正是“能否分辨不正确程序”的考点。

**必须补三条“错误规则”（实测结论）**：只写合法规则时，`08` 会被切成 `INT_CONST "0"` + `INT_CONST "8"`，`1uu` 会切成 `INT_CONST "1u"` + `ID "u"`，`0x` 会切成 `INT_CONST "0"` + `ID "x"`——三者都**不是词法错误**，只会变成语法错误，诊断也指向错误的位置。因此在合法规则**之后**追加：

| 规则 | 作用 | 放在哪条之后 |
| --- | --- | --- |
| `0[xX]` | 报 “hex constant without digits” | 十六进制规则之后 |
| `0[0-9]+` | 报 “invalid digit in octal constant” | 八进制规则之后 |
| `[0-9]+[uUlL]+` | 报 “invalid integer suffix” | 三条整数规则之后 |

Flex 取最长匹配，同长取先出现者。确保 `017`、`1ul`、`0x2ALL` 走合法规则。上述三条是最低覆盖，十六进制非法后缀 `0x2Auu`、含后缀的非法八进制 `08u` 也须各报告一个完整片段。

### 6.2 浮点

| 项 | 规则 |
| --- | --- |
| 完整正则 | `([0-9]+\.[0-9]*\|\.[0-9]+)([eE][+-]?[0-9]+)?[fFlL]?` 或 `[0-9]+[eE][+-]?[0-9]+[fFlL]?` |
| 指数 | `[eE][+-]?[0-9]+`，允许跟在带小数点和纯整数形式之后，见 `overview.md` §2.2 |
| 后缀 | `f/F` 或 `l/L` |
| 合法样例 | `1.5`、`.5`、`1.`、`1.5f`、`1e5`、`1.5e-3`、`1.e3` |
| `1.f` | 整体为 `FLOAT_CONST "1.f"`，`f` 是合法后缀 |
| `1.5.5` | 切成两个浮点 `1.5` 与 `.5`，**不是词法错误**，属语法层（放在 `invalid/syn/`） |

浮点与成员访问的 `.`、`->` 共存，依赖 Flex 最长匹配；`a.x` 中 `a` 是标识符，`.x` 不会被误判为浮点起点。注意 `1abc` 也属“合法 token 序列、语法错误”：切成 `INT_CONST "1"` + `ID "abc"`。

### 6.3 字符与字符串

| 项 | 规则 |
| --- | --- |
| 字符常量 | `'` 单个字符或转义 `'`，**空字符常量 `''` 非法** |
| 字符串常量 | `"` 任意长度字符序列 `"`，**空串 `""` 合法** |
| 合法转义 | `\'` `\"` `\\` `\n` `\t` |
| 非法 | 未闭合、其他转义（如 `\q`）、字符常量含多字符 |

## 7. 空白

`space`、`\t`、`\n`、`\r` 全部跳过并更新位置。**`\r` 必须包含**，否则 Windows 检出的 CRLF 源文件会把 `\r` 判为非法字符，L1 测试在本机能过、在助教机器上失败。

## 8. 冻结与变更流程

1. M1 冻结 v1.0。所有权按 `docs/roles.md` 执行，禁止直接修改对方文件。
2. 变更须列出旧值、新值、受影响文件和回归样例。范围包含 Token、语义值、运行时、输出、路径、退出码和测试预期。
3. 文件 DRI 修改并提交，另一方评审通过后方可合入。先更新契约，再同步受影响的实现与用例，重跑冲突检查和相应测试。

## 9. 双方自检清单

**A（lexer 侧）**
- [ ] `lexer.l` 只通过 `#include "parser.tab.h"` 取 token，不自定义 token 常量
- [ ] `YY_USER_ACTION` 中维护 `g_tok_line`/`g_tok_col`，不使用 `%option yylineno`
- [ ] 错误片段只调用一次 `report_lex_error` 并跳过，只有 driver 在 `--tokens` 下输出 `ILLEGAL`
- [ ] 空白规则包含 `\r`
- [ ] `--tokens` 输出格式与 `testplan.md` §3 完全一致

**B（parser 侧）**
- [ ] `%token` 清单与本文档 §2 一一对应，无遗漏无多余
- [ ] `%union` 与本文档 §3 一致
- [ ] `%define parse.error verbose`，`yyerror` 用 `g_tok_line`/`g_tok_col` 定位
- [ ] 不使用 `%locations`、不使用错误恢复规则
- [ ] `make -C compiler conflicts` 零冲突，保留 `%expect 0`，禁止非零预期
