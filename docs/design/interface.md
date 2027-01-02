# 接口约定（Interface）

> 状态：草案 v0.1 · 维护人：A、B · **冻结后任何改动需两人同时确认**
>
> 本文档是 A（`lexer.l`）与 B（`parser.y`）之间唯一的契约。目标：A 只读本文档就能写 lexer，B 只读本文档就能写 parser，双方不需要再互相提问。

## 1. 编译管线与运行模式

```
source.c ──lexer.l──> token 流 ──parser.y──> 语法判定 ──> 退出码
                            │
                            └── driver.c 也支持绕过 parser，直接打印 token 流（--tokens）
```

单一可执行文件 `build/compiler`，两种模式：

| 调用 | 行为 | 用途 |
| --- | --- | --- |
| `build/compiler FILE` | 词法 + 语法分析；合法则静默退出 0 | L2/L3 测试、最终交付 |
| `build/compiler --tokens FILE` | 只跑词法，逐行打印 token 流 | L1 测试，**不依赖 B 的 grammar，A 可独立开发** |

`--tokens` 模式只依赖 `parser.tab.h`（token 常量）存在，不依赖 `yyparse` 是否正确实现。这是 A 不被 B 阻塞的关键。

## 2. Token 清单（B 原样抄进 `parser.y`）

命名规则：关键字与字面量用大写名字；**单字符运算符一律用 Bison 的字符字面量**（如 `'+'`、`'['`），不声明 `%token`；仅多字符运算符需要命名。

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

**B 自检**：`%token` 清单必须与 §2.1（23 个）+ §2.2（5 个）+ §2.3（21 个）逐项对齐，共 49 个命名 token，无遗漏无多余。

## 3. `%union` 与数据通道

```c
%union {
    long long  int_val;    /* INT_CONST 的数值，已按进制解码 */
    double     float_val;  /* FLOAT_CONST 的数值 */
    char      *str;        /* ID 名称；CHAR_CONST / STRING_CONST 的原始词素 */
}
```

- **解析器为全局（非纯）模式**：不启用 `%define api.pure`，`lexer.l` 也不需要 `%option bison-bridge`。`yylval` 由 Bison 生成，flex 直接赋值。这是本项目最简单的组合，避免传参签名不一致。
- **`str` 只承载 `ID`、`CHAR_CONST`、`STRING_CONST`**：`lexer.l` 用 `malloc` 复制 `yytext`，生命周期到进程结束（本项目不做语义分析，退出即回收；因此不以 sanitizer 结果作门禁）。
- **`int_val` / `float_val` 的存在意义是测试**：`017` 必须解成 15、`0x2ALL` 必须解成 42。这让 L1 测试可以直接断言数值，抓出进制与后缀解析的 bug。`float_val` 一律按 `double` 存（`f` 后缀也不降精度）。
- **`--tokens` 的打印不在 `lexer.l` 里**：`lexer.l` 只负责产出 token 与语义值，打印由 `driver.c` 的 `print_token(kind, yytext, yylval)` 完成，`g_tokens_mode` 也定义在 `driver.c`。这样词法规则与输出格式解耦，改格式不动规则。

## 4. 位置信息

**不使用 Bison 的 `%locations`**（会引入 `YYLTYPE` 的额外传参），改用两个全局量，由 `lexer.l` 在每个 token 起点更新：

```c
extern int g_tok_line;   /* 当前 token 起始行，1 起 */
extern int g_tok_col;    /* 当前 token 起始列，1 起 */
```

实现方式：在 `lexer.l` 中自定义 `YY_USER_ACTION`，先记录起点，再按 `yytext` 推进 `g_line`/`g_col`（`'\n'` 换行、列归 1）。**不使用 `%option yylineno`**，因为 flex 该选项的递增时机随版本不同，自定义更可移植、也便于断言。

`YY_USER_ACTION` 对**每一条规则**都会执行，包括空白规则与错误规则——所以空白/换行必须靠规则匹配（不要塞进 `yywrap` 之类的钩子），否则行列会漂。验证方式：L1 用例里放一个跨行的程序，断言第二个 token 的行号。

`yyerror` 拿不到 token（Bison 默认只传消息），因此诊断里打印 `g_tok_line`/`g_tok_col` 指向**当前正在处理的 token 起点**。这是刻意选择的近似：对“报错行号”这个测试断言而言足够准确，且免去 `%locations` 的复杂度。

## 5. 错误处理与退出码

### 5.1 词法错误：报告后跳过，继续扫描

遇到非法字符、未闭合字符串/字符、非法转义、非法后缀（`1uu`）、八进制含 `8`/`9`（`08`）：

1. 向 `stderr` 打印 `文件:行:列: error: 说明: '词素'`；
2. `g_errors++`；
3. **丢弃该字符（或该错误片段）继续扫描**，不 `exit`、不中止。

理由：测试要能在一个文件里验多个词法错误，且词法错误大量出现时中止扫描会让诊断信息残缺。

### 5.2 语法错误：立即中止

`yyerror` 打印同格式消息、`g_errors++`，`yyparse` 返回非 0，`driver` 立即退出，**不做错误恢复**（不写 `error ';'` 之类的恢复规则）。理由：语法错误恢复会引入额外冲突，与门禁 G2 冲突；而本项目不需要“一次报全部语法错误”。

### 5.3 返回值与全局量

```c
extern int g_errors;   /* 词法 + 语法错误总数，定义在 driver.c */
```

`main` 返回 `g_errors ? 1 : 0`。文件无法打开时打印 `error: cannot open FILE` 并返回 2。

### 5.4 消息格式（测试会断言，不要随意改动）

```
文件:行:列: error: 说明
```

测试对 L3 用例只断言“退出码非零 + 能从 stderr 中提取到 `:行:列: error:` 形式的诊断且行号落点正确”，**不比对说明文字**，也不锚定消息开头。原因有两条：措辞会随 Bison 版本变化；Windows 盘符 `C:` 会让 `^[^:]+:\d+` 这类锚定开头的正则直接失效（`C:\path\f.c:3:5: error:` 里第一个 `:` 后面是 `\`）。

因此统一规定：**测试只做 `:(\d+):(\d+): error:` 的行内提取**，不匹配文件名部分（见 `testplan.md` §4）。说明文字用英文，避免终端编码问题。

## 6. 常量词法细则（A 实现、B 依赖）

### 6.1 整数

| 项 | 规则 |
| --- | --- |
| 十进制 | `[1-9][0-9]*` |
| 八进制 | `0[0-7]*`（`0` 单独合法；`08`、`09` 非法） |
| 十六进制 | `0[xX][0-9a-fA-F]+`（`0x` 后无数字非法） |
| 后缀 | `u/U` 与 `l/L`、`ll/LL` 的**合法组合**：无、`u`、`l`、`ll`、`ul`、`lu`、`ull`、`llu`；大小写任意；**顺序不限** |
| 禁止 | `1uu`、`1lll`、`1lL` 等重复后缀 |

后缀必须写成显式枚举，不能用 `[uUlL]{0,3}` 之类的宽松写法，否则会错误接受 `1uu`——那正是“能否分辨不正确程序”的考点。

**必须补三条“错误规则”（实测结论）**：只写合法规则时，`08` 会被切成 `INT_CONST "0"` + `INT_CONST "8"`，`1uu` 会切成 `INT_CONST "1u"` + `ID "u"`，`0x` 会切成 `INT_CONST "0"` + `ID "x"`——三者都**不是词法错误**，只会变成语法错误，诊断也指向错误的位置。因此在合法规则**之后**追加：

| 规则 | 作用 | 放在哪条之后 |
| --- | --- | --- |
| `0[xX]` | 报 “hex constant without digits” | 十六进制规则之后 |
| `0[0-9]+` | 报 “invalid digit in octal constant” | 八进制规则之后 |
| `[0-9]+[uUlL]+` | 报 “invalid integer suffix” | 三条整数规则之后 |

Flex 取最长匹配、同长取先出现者，所以 `017`、`1ul`、`0x2ALL` 仍走合法规则，只有 `08`、`1uu`、`1lll`、`0x` 落到错误规则。实测（flex 2.6.4）：加这三条后 `08`→`ILLEGAL [08]`、`1uu`→`ILLEGAL [1uu]`、`0x`→`ILLEGAL [0x]`，而 `017`→`INT_CONST [017]`、`1ul`→`INT_CONST [1ul]`、`0x2ALL`→`INT_CONST [0x2ALL]` 不受影响。

### 6.2 浮点

| 项 | 规则 |
| --- | --- |
| 完整正则 | `([0-9]+\.[0-9]*\|\.[0-9]+)([eE][+-]?[0-9]+)?[fFlL]?` 或 `[0-9]+[eE][+-]?[0-9]+[fFlL]?` |
| 指数 | `[eE][+-]?[0-9]+`，可跟在“带小数点”与“纯整数”两种形式之后（宽松项，见 `overview.md` §2.2） |
| 后缀 | `f/F` 或 `l/L` |
| 合法样例 | `1.5`、`.5`、`1.`、`1.5f`、`1e5`、`1.5e-3`、`1.e3` |
| `1.f` 的实际行为 | **整体是一个浮点常量** `FLOAT_CONST "1.f"`（`1.` 后接合法后缀 `f`）。实测确认，v0.2 之前文档里“不匹配浮点”的说法是错的 |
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

1. M1 之前：本文档可自由修改。
2. M1 之后：任何 token 名、`%union` 成员、消息格式的改动，需 A、B 双方确认，并在 `docs/ai-logs/` 对应记录中写明变更原因。
3. 新增 token（例如将来启用 `? :`）必须先改本文档 §2，再改 `parser.y`，最后改 `lexer.l`——顺序不能颠倒，否则测试基线会漂移。

## 9. 双方自检清单

**A（lexer 侧）**
- [ ] `lexer.l` 只通过 `#include "parser.tab.h"` 取 token，不自定义 token 常量
- [ ] `YY_USER_ACTION` 中维护 `g_tok_line`/`g_tok_col`，不使用 `%option yylineno`
- [ ] 无 `exit()`；词法错误只计数并继续
- [ ] 空白规则包含 `\r`
- [ ] `--tokens` 输出格式与 `testplan.md` §3 完全一致

**B（parser 侧）**
- [ ] `%token` 清单与本文档 §2 一一对应，无遗漏无多余
- [ ] `%union` 与本文档 §3 一致
- [ ] `%define parse.error verbose`，`yyerror` 用 `g_tok_line`/`g_tok_col` 定位
- [ ] 不使用 `%locations`、不使用错误恢复规则
- [ ] `make conflicts` 零冲突；`%expect 0` 允许（硬门禁），`%expect 非零` 禁止（掩盖冲突）
