%{
#include "runtime.h"
%}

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

%define parse.error verbose
%expect 0

%token VOID CHAR SHORT INT LONG UNSIGNED FLOAT DOUBLE
%token STRUCT UNION ENUM SIZEOF
%token IF ELSE SWITCH CASE DEFAULT WHILE DO FOR BREAK CONTINUE RETURN

%token <str> ID
%token <int_val> INT_CONST
%token <float_val> FLOAT_CONST
%token <str> CHAR_CONST STRING_CONST

%token ARROW INC DEC SHL SHR LE GE EQ NE ANDAND OROR
%token MUL_ASSIGN DIV_ASSIGN MOD_ASSIGN ADD_ASSIGN SUB_ASSIGN
%token SHL_ASSIGN SHR_ASSIGN AND_ASSIGN XOR_ASSIGN OR_ASSIGN

%%

program: /* empty */ ;

%%

void yyerror(const char *msg)
{
    fprintf(stderr, "%s:%d:%d: error: %s\n", g_filename, g_tok_line, g_tok_col, msg);
    ++g_errors;
}
