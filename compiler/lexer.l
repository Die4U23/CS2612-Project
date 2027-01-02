%option noyywrap noinput nounput nodefault never-interactive

%{
#include "runtime.h"
#include "parser.tab.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

int g_tok_line = 1;
int g_tok_col = 1;
static int line = 1, col = 1;

#define YY_USER_ACTION do { \
    g_tok_line = line;      \
    g_tok_col = col;        \
    col += yyleng;          \
} while (0);

#define LEX_ERROR(msg) report_lex_error(g_tok_line, g_tok_col, yytext, msg)
%}

%%

[ \t\r]+                  ;
\n                        { ++line; col = 1; }
"int"                     { return INT; }
[a-zA-Z_][a-zA-Z_0-9]*    {
                              yylval.str = malloc(yyleng + 1);
                              if (!yylval.str) YY_FATAL_ERROR("out of memory");
                              memcpy(yylval.str, yytext, yyleng + 1);
                              return ID;
                          }
0[xX][0-9a-fA-F]+|0[0-7]*|[1-9][0-9]* {
                              errno = 0;
                              yylval.int_val = strtoll(yytext, NULL, 0);
                              if (errno == ERANGE) LEX_ERROR("integer out of range");
                              else return INT_CONST;
                          }
0[xX]                     { LEX_ERROR("hex constant without digits"); }
0[0-9]+                   { LEX_ERROR("invalid digit in octal constant"); }
[][(){};,.=:+*/%<>&^|!~-] { return yytext[0]; }
.                         { LEX_ERROR("illegal character"); }
<<EOF>>                   { g_tok_line = line; g_tok_col = col; return 0; }

%%
