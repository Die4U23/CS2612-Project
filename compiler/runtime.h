#ifndef CS2612_RUNTIME_H
#define CS2612_RUNTIME_H

#include <stdio.h>

/* driver.c initializes these before scanning. */
extern int g_errors;           /* report_lex_error and yyerror increment, main reads. */
extern int g_tokens_mode;      /* main sets, driver output routines read. */
extern const char *g_filename; /* main sets, both diagnostic routines read. */

/* lexer.l updates the current start position. Diagnostics and driver read it. */
extern int g_tok_line;
extern int g_tok_col;

/* Flex defines yyin in lex.yy.c. The driver selects the stream, Flex reads it. */
extern FILE *yyin;
extern char *yytext; /* Flex updates the lexeme, driver reads it before the next scan. */

int yylex(void);               /* lexer.l, called by yyparse or the token driver. */
int yyparse(void);             /* Bison generates it from parser.y for main. */
void yyerror(const char *msg); /* parser.y, called by Bison or a parser action. */

/* driver.c, called by lexer.l once per rejected fragment before skipping it. */
void report_lex_error(int line, int col, const char *raw, const char *msg);

#endif
