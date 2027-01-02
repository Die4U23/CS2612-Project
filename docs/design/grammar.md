# 文法设计（Grammar）

> 状态：冻结版 v1.0 · 唯一维护人：B · 评审人：A
>
> 本文规定正式文法。M1 仅冻结声明、语义值与诊断，起始规则为空。§3.3 是历史方案对比，不能代替正式文法的验证。

## 1. 目标与硬性约束

| 约束 | 来源 |
| --- | --- |
| 零冲突（S/R 与 R/R 都为 0） | Quiz0930b 第 1 节：“使用 Bison 语法分析器不应当产生冲突” |
| 覆盖 【B】~【J】全部条目 | 见 `overview.md` §2 |
| 纯语法识别，不建 AST、不建类型表 | 【E】递归识别花括号嵌套，不做类型匹配 |
| 不使用 GLR、不使用错误恢复规则 | 门禁 G2 的可信度 |
| `%expect 0` 允许，`%expect 非零` 禁止 | 前者是硬门禁，后者是掩盖冲突 |

## 2. 分层总览

```
translation-unit
└── external-declaration
    ├── function-definition      declaration-specifiers declarator compound-statement
    └── declaration              declaration-specifiers init-declarator-list? ';'

declaration-specifiers ──> type-specifier ──> basic-type | struct-or-union-specifier | enum-specifier
declarator ─────────────> pointer? direct-declarator（递归：指针 / 数组 / 函数后缀 / 括号）

compound-statement ──> block-item* ──> declaration | statement
statement ──> 表达式语句 | 选择 | 循环 | 跳转 | case/default

expression ──> assignment (',' assignment)*
assignment ──> binary | unary assign-op assignment
binary     ──> cast (二元运算符用优先级声明消歧)
cast       ──> unary | '(' type-name ')' cast
unary      ──> postfix | 前缀运算 | sizeof
postfix    ──> primary ('[' … ']' | '(' 实参表 ')' | '.' ID | '->' ID | '++' | '--')*
primary    ──> ID | 常量 | '(' expression ')'
```

强制类型转换位于 **cast 层**，以确保 `(int *)p` 能作为普通表达式出现，见 §5.1。

本文档的文法片段中，`X_opt` 表示“可选的 X”（正式实现时展开成 `X` 与空产生式两条规则）。

## 3. 关键决策一览

| # | 问题 | 决定 | 理由（含实测） |
| --- | --- | --- | --- |
| D1 | 具体声明符与抽象声明符要不要写两套 | **声明符只用一套**（名字可选）；**类型名单独用抽象声明符** | 写两套 + `any_declarator` 中转会产生 2 个 S/R 冲突（§3.3 变体 v3）；一套统一 + 类型名用抽象声明符是 0 冲突（v7） |
| D2 | `basic-type` 用枚举还是 `type-specifier+` 宽松拼接 | **枚举 20 条** | 宽松拼接会接受 `int int`、`long long long`；枚举版本零冲突 |
| D3 | 表达式优先级用层次文法还是优先级声明 | 结构层（cast/unary/postfix/primary）用层次；二元运算符用平面规则 + `%left/%right` | 层次版零冲突；平面二元规则由优先级静默消歧，不产生 conflict 报告 |
| D4 | 悬空 else | `%nonassoc THEN` / `%nonassoc ELSE` + `%prec THEN` | 标准解法，显式声明比依赖默认 shift 更可解释 |
| D5 | `for` 初始化里是否允许声明 | **不允许**，`FOR '(' expression_opt ';' … ')'` | 【I】节明文禁止；同时消掉一个经典冲突 |
| D6 | 是否启用 `%locations`、纯解析器 | **都不启用** | 见 `interface.md` §3~§4 |
| D7 | 是否启用错误恢复（`error ';'`） | 不启用 | 恢复规则极易引入新冲突 |
| D8 | 函数指针不能做函数头（【D】）如何在语法层拒绝 | **文法不区分，在 `function_definition` 的语义动作里查声明符形状** | 语法层拆出 `function_declarator` 实测产生 1 S/R + 1 R/R 冲突（v4），不可采用；形状检查不影响冲突数，见 §4.4 |

### 3.3 历史变体记录（Bison 3.8.2）

| 变体 | 与本版差异 | 结果 | 结论 |
| --- | --- | --- | --- |
| v1 | `binary_expression` 基项写 `unary_expression` | 0 冲突 | cast 不可达，`(int *)p;` 会被拒绝 |
| v2 | `binary_expression` 基项写 `cast_expression`，赋值左部仍 `unary_expression`（**本版采用**） | 0 冲突 | 最小修正即可，不必改赋值左部 |
| v3 | 拆 `declarator` / `abstract_declarator`，用 `any_declarator` 中转 | **2 个 S/R** | 参数声明无法区分括号声明符与无参函数后缀 |
| v4 | 函数定义改用独立 `function_declarator` | **1 S/R + 1 R/R** | 声明符与函数声明符共享长前缀，归约时冲突 → 不可采用 |
| v6 | 统一声明符，且类型名也用统一声明符 | 0 冲突 | 但 `sizeof(int x)` 被接受（类型名里出现具体声明符） |
| v7 | 统一声明符 + 类型名只用抽象声明符（**本版采用**） | 0 冲突 | 既满足【C】`sizeof(int (*)(int x))`，又拒绝 `sizeof(int x)` |

正式实现须按 §10 重跑冲突检查，并通过 §4.4 对应的程序用例。

## 4. 声明符（全项目最容易出问题的地方）

### 4.1 采用的规则

```bison
/* 一套声明符：名字可选，抽象形式与具名形式合并 */
declarator
    : pointer_opt direct_declarator
    | pointer                      /* 无名字的纯指针形式，如 sizeof(int *) */

declarator_opt
    : /* empty */ | declarator

pointer_opt
    : /* empty */ | pointer

pointer
    : '*' | '*' pointer

direct_declarator
    : ID
    | '(' declarator ')'
    | direct_declarator '[' constant_expression_opt ']'
    | direct_declarator '(' parameter_type_list_opt ')'
    | '[' constant_expression_opt ']'                       /* 无名字的数组形式 */
    | '(' parameter_type_list_opt ')'                        /* 无名字的函数后缀 */

parameter_declaration
    : declaration_specifiers declarator_opt                   /* 参数里允许 int / int x 两种 */

/* 类型名只接受抽象声明符，拒绝 sizeof(int x) */
abstract_declarator
    : pointer direct_abstract_declarator_opt
    | direct_abstract_declarator

direct_abstract_declarator
    : '(' abstract_declarator ')'
    | '[' constant_expression_opt ']'
    | '(' parameter_type_list_opt ')'
    | direct_abstract_declarator '[' constant_expression_opt ']'
    | direct_abstract_declarator '(' parameter_type_list_opt ')'

type_name
    : declaration_specifiers abstract_declarator_opt
```

### 4.2 三个必须守住的细节

1. **统一声明符的 `declarator` 允许空名字**，靠 `'[' … ']'` 与 `'(' … ')'` 两个“无名字后缀”产生式覆盖抽象形态；**但不能让整个 `declarator` 派生空**，否则 `()` 会同时匹配“空括号声明符”和“空参数表”，回到 v3 的冲突。空括号 `()` 永远只解释为空参数表。
2. 抽象声明符沿用 §4.1 的写法，单独的 `*` 由 `pointer direct_abstract_declarator_opt` 派生。
3. 类型名的外层禁止具体名字，内嵌参数可以具名。接受 `sizeof(int (*)(int x))`，拒绝 `sizeof(int x)`。函数定义的外层参数另按 §4.4 检查。

### 4.3 必须能通过的具体形态（来自 【C】【D】）

| 输入 | 归约路径要点 |
| --- | --- |
| `int * get(int i)` | `pointer_opt='*'` + `direct_declarator` 函数后缀 |
| `int (*fp)(int x)` | `'(' declarator ')'` 内含 `*fp`，再挂函数后缀 |
| `int apply(int (*callback)(int x), int y)` | 参数 1 具名、参数 2 具名 |
| `int apply(int (*)(int), int)` | 第一个参数用括号内的无名指针加函数后缀，外层无名，仅可声明 |
| `int sum(int a[10])` / `int sum(int a[], int n)` | 数组后缀 + 可选维度 |
| `int sum_rows(int (*a)[3], int n)` | 括号声明符 + 数组后缀 |
| `sizeof(int (*)[3])` | 类型名 = specifiers + 抽象声明符 |
| `sizeof(int (*)(int x))` | 同上，参数含名字 |

### 4.4 函数定义的形状检查（D8）

M4 在 `parser.y` 中为 `declarator`、`direct_declarator` 绑定 `%type <decl>`。M1 已在 `%code requires` 定义 `DeclInfo { int shape; int params_named; }`，由 B 内部使用。声明和定义共用声明符，只在函数体前执行检查。

| 归约 | `shape` | `params_named` |
| --- | --- | --- |
| `ID` | 0，直接名字 | 0 |
| 直接名字加函数后缀 | 1，函数头候选 | 取本层形参表判定值 |
| 返回值指针前缀，如 `int *get(int i)` | 透传直接声明符 | 透传 |
| 具名数组、括号包裹的具名声明符、非直接名字加函数后缀 | 2，具名但不能做函数头 | 0 |
| 无名指针、无名后缀及其派生形式 | 3，无名 | 0 |

形参表为空或仅有单独的 `void` 时取 1。其他情况逐项检查本层形参是否有名字，全部具名取 1，否则取 0。省略声明符和形状 3 均为无名。括号、数组、指针及其后缀必须保留有无名字的区别。检查 `int (*callback)(int)` 时只看 `callback`，不把内层的 `int` 当作外层无名形参。

```bison
function_definition
    : declaration_specifiers declarator
      {
          if ($2.shape != 1 || !$2.params_named) {
              yyerror("invalid function header");
              YYABORT;
          }
      }
      compound_statement
    ;
```

必须接受 `int add(int, int);`、`int apply(int (*)(int), int);`、`int apply(int (*callback)(int), int y) { return 0; }` 和 `int *get(int i) {}`。
必须拒绝 `int add(int, int) { return 0; }`、`int apply(int (*)(int), int) { return 0; }`、`int (*fp)(int) {}`、`int x {}`、`int a[3] {}`。每个失败用例只报告一次并立即返回 1。

## 5. 表达式

### 5.1 层次与一个必须避免的写法

```bison
expression
    : assignment_expression
    | expression ',' assignment_expression

assignment_expression
    : binary_expression
    | unary_expression assign_op assignment_expression      /* 右结合 */

binary_expression
    : cast_expression                                        /* 基项必须是 cast，不能是 unary */
    | binary_expression '+' binary_expression                /* 其余二元同构，略 */
    | ...

cast_expression : unary_expression | '(' type_name ')' cast_expression
```

**基项写成 `unary_expression` 会让强制类型转换表达式无法出现在表达式顶层**：`cast_expression` 只作为一元运算符的操作数被引用，永远不会成为一条完整表达式的根节点。结果 `(int *)p;`、`int a = (int)b;`、`(char *)0` 作初始化器全部被判语法错误，而【C】与【E】都要求它们合法。这个错误不体现为冲突（v1 实测 0 冲突），只体现为**能力缺失**，所以必须靠 L1/L2 用例兜住。

赋值左部保持 `unary_expression` 即可，不需要改成 `cast_expression`（v2 实测 0 冲突）。`a + b = c` 会被拒绝，与 C 一致。

### 5.2 优先级声明（低 → 高）

```bison
%right '=' MUL_ASSIGN DIV_ASSIGN MOD_ASSIGN ADD_ASSIGN SUB_ASSIGN
           SHL_ASSIGN SHR_ASSIGN AND_ASSIGN XOR_ASSIGN OR_ASSIGN
%left  OROR
%left  ANDAND
%left  '|'
%left  '^'
%left  '&'
%left  EQ NE
%left  '<' '>' LE GE
%left  SHL SHR
%left  '+' '-'
%left  '*' '/' '%'
%right UMINUS UPLUS NOT BITNOT DEREF ADDROF
%nonassoc THEN
%nonassoc ELSE
```

赋值右结合由 §5.1 的结构保证。优先级声明随 v1.0 冻结，变更按 `interface.md` §8 执行。`THEN` 和一元优先级标记只供 Bison 消歧，lexer 不返回它们，不计入 49 个正式命名 Token。

前缀运算的优先级标记如下。

```bison
unary_expression
    : postfix_expression
    | INC unary_expression
    | DEC unary_expression
    | '-' cast_expression %prec UMINUS
    | '+' cast_expression %prec UPLUS
    | '!' cast_expression %prec NOT
    | '~' cast_expression %prec BITNOT
    | '*' cast_expression %prec DEREF
    | '&' cast_expression %prec ADDROF
    | SIZEOF unary_expression
    | SIZEOF '(' type_name ')'
```

【H】的考点 `*p->ptr` 由层次保证：`postfix` 在最内层，`p->ptr` 先归约，再被一元 `*` 作用。

### 5.3 postfix 与实参表

```bison
postfix_expression
    : primary_expression
    | postfix_expression '[' expression ']'
    | postfix_expression '(' argument_expression_list_opt ')'
    | postfix_expression '.' ID
    | postfix_expression ARROW ID
    | postfix_expression INC
    | postfix_expression DEC

argument_expression_list
    : assignment_expression
    | argument_expression_list ',' assignment_expression
```

实参表内部**必须用 `assignment_expression`**，不能用 `expression`：否则 `f(a, b)` 里的逗号会与逗号运算符产生歧义，`f((a, b))` 也无法区分。下标 `[ ]` 内部用 `expression`（允许逗号），这是 C 的原有区别。

### 5.4 常量表达式

```bison
constant_expression_opt : /* empty */ | constant_expression
constant_expression     : binary_expression
```

用于数组维度与 `sizeof(int [3])`。`case` 与枚举值不走这条规则，按 §6、§7 单独收窄。

## 6. 语句

```bison
statement
    : compound_statement
    | expression_statement          /* ';' | expression ';' */
    | IF '(' expression ')' statement %prec THEN
    | IF '(' expression ')' statement ELSE statement
    | SWITCH '(' expression ')' statement
    | CASE INT_CONST ':' statement
    | CASE CHAR_CONST ':' statement
    | CASE ID ':' statement
    | DEFAULT ':' statement
    | WHILE '(' expression ')' statement
    | DO statement WHILE '(' expression ')' ';'
    | FOR '(' expression_opt ';' expression_opt ';' expression_opt ')' statement
    | BREAK ';'
    | CONTINUE ';'
    | RETURN ';'
    | RETURN expression ';'
```

- `for` 三处子句全部可选 → `for (;;)` 合法。
- `case` 后只接 `INT_CONST`、`CHAR_CONST` 或 `ID`。
- `case`/`default` 直接挂在 `statement` 上，不检查是否真在 `switch` 内（那是语义）。

## 7. 结构体、联合体、枚举、初始化

```bison
basic_type
    : VOID | CHAR | UNSIGNED CHAR
    | SHORT | SHORT INT | UNSIGNED SHORT | UNSIGNED SHORT INT
    | INT | UNSIGNED INT
    | LONG | LONG INT | UNSIGNED LONG | UNSIGNED LONG INT
    | LONG LONG | LONG LONG INT
    | UNSIGNED LONG LONG | UNSIGNED LONG LONG INT
    | FLOAT | DOUBLE | LONG DOUBLE
    ;                                    /* 恰好 20 条，与【B】逐字对应 */

struct_or_union_specifier
    : STRUCT id_opt '{' struct_declaration_list '}'
    | UNION  id_opt '{' struct_declaration_list '}'
    | STRUCT ID
    | UNION  ID

struct_declaration : declaration_specifiers struct_declarator_list ';'
struct_declarator_list : declarator | struct_declarator_list ',' declarator

enum_specifier
    : ENUM id_opt '{' enumerator_list comma_opt '}'
    | ENUM ID
enumerator : ID | ID '=' INT_CONST

initializer
    : assignment_expression
    | '{' initializer_list comma_opt '}'
    | '{' '}'
```

- **`basic_type` 恰好 20 条**，逐字对应【B】的拼写。**裸 `unsigned` 不在其中**，`unsigned x;` 会被拒绝——这是按题目“以下是全部基本类型”的字面口径，记在 §9 O7。
- `struct { int x, y; } point;` 靠 `id_opt` 实现【F】的“域定义时定义并使用”。
- 【E】纯语法识别，递归接受 `{{1,2},{3,4}}` 与 `{1,2,3,4}`，不建 AST，不检查与类型的对应关系。
- `char *values2[] = {(char *)0, (char *)values2};` 依赖 cast 出现在初始化器里，题面处理见 `testplan.md` §5.4。

## 8. 冲突清单与消解手段

| 编号 | 潜在冲突 | 触发原因 | 消解手段 | 状态 |
| --- | --- | --- | --- | --- |
| C1 | 悬空 else | 两条 if 规则共享前缀 | `%nonassoc THEN/ELSE` + `%prec THEN` | 已验证 |
| C2 | 参数里的 `(` 歧义 | 拆分声明符 + `any_declarator` | 改为统一声明符 | v3→v7 实测消除 |
| C3 | 函数定义与函数指针声明 | 拆 `function_declarator` | 不拆，改语义动作检查（§4.4） | v4 实测有冲突 |
| C4 | 抽象声明符单独 `*` | 双分支都派生 `*` | `pointer direct_opt | direct` | 已验证 |
| C5 | 空括号歧义 | `()` 既可作空参数表又可作空括号 | 声明符不得整体派生空 | 已验证 |
| C6 | cast 与括号表达式 | `'(' … ')'` 两种解释 | 类型名必以类型关键字开头，且无 `typedef`，FIRST 集不交 | 已验证 |
| C7 | `sizeof` 两种形态 | `sizeof(type)` 与 `sizeof(expr)` | 同上 | 已验证 |
| C8 | `struct T {` 与 `struct {` | 标签可选 | LALR(1) 用 `{` / ID / `;` 区分 | 已验证 |
| C9 | `for` 内声明 | 声明与表达式共享前缀 | 直接不允许（D5） | 已验证 |
| C10 | 初始化列表尾逗号 | `,` 既分隔也收尾 | 收尾 `,` 后只能展望 `}` | 已验证 |
| C11 | 一元/二元同形 | `- * & +` 两种角色 | `%prec` 标注 | 已验证 |
| C12 | 实参表逗号 | 用 `expression` 会与逗号运算符冲突 | 用 `assignment_expression` | 已验证 |

表中“已验证”仅指历史变体。当前实现的结果以 §10 为准。

## 9. 冻结决议

| 编号 | 判定 |
| --- | --- |
| O1 | `case` 只接整数、字符常量或标识符 |
| O2 | 枚举显式值只接 `INT_CONST` |
| O3 | 拒绝三元运算符 |
| O4 | 接受 `int;` 和单独的结构体声明。类型本身必须匹配 §7 |
| O5 | 接受 `enum Color;` |
| O6 | `signed` 按标识符处理，不能作类型关键字 |
| O7 | 裸 `unsigned;`、`unsigned x;` 均拒绝，接受 `unsigned int x;` |
| O8 | 函数定义必须执行 §4.4 检查，失败时先调用 `yyerror`，立即执行 `YYABORT;` |

## 10. 验证命令

仓库根目录执行 `make -C compiler conflicts`。由 Makefile 以 Bison 的两类冲突警告为错误，生成 `compiler/build/parser.tab.c` 和 `compiler/build/parser.tab.h`。保留 `%expect 0`，S/R 与 R/R 均须为 0。M1 的空起始规则仅用于接口验收。正式文法接入后再由 A 执行 `make -C compiler test` 和 `make -C compiler smoke`。
