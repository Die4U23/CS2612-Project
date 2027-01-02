#include "runtime.h"
#include "parser.tab.h"

#include <string.h>

int g_errors;
int g_tokens_mode;
const char *g_filename;

static void print_raw(const char *raw)
{
    putchar('"');
    for (; *raw; ++raw) {
        switch (*raw) {
        case '"':  fputs("\\\"", stdout); break;
        case '\\': fputs("\\\\", stdout); break;
        case '\n': fputs("\\n", stdout); break;
        case '\r': fputs("\\r", stdout); break;
        case '\t': fputs("\\t", stdout); break;
        default:   putchar((unsigned char)*raw);
        }
    }
    putchar('"');
}

void report_lex_error(int line, int col, const char *raw, const char *msg)
{
    fprintf(stderr, "%s:%d:%d: error: %s: '%s'\n", g_filename, line, col, msg, raw);
    ++g_errors;
    if (g_tokens_mode) {
        printf("%d:%d ILLEGAL ", line, col);
        print_raw(raw);
        putchar('\n');
    }
}

static void print_token(int kind)
{
    printf("%d:%d ", g_tok_line, g_tok_col);
    switch (kind) {
    case INT:       fputs("INT ", stdout); break;
    case ID:        fputs("ID ", stdout); break;
    case INT_CONST: fputs("INT_CONST ", stdout); break;
    default:        printf("'%c' ", kind);
    }
    print_raw(yytext);
    if (kind == INT_CONST)
        printf(" %lld", yylval.int_val);
    putchar('\n');
}

int main(int argc, char **argv)
{
    g_tokens_mode = argc > 1 && strcmp(argv[1], "--tokens") == 0;
    if (argc != 2 + g_tokens_mode) {
        fprintf(stderr, "usage: %s [--tokens] FILE\n", argv[0]);
        return 2;
    }

    g_filename = argv[argc - 1];
    yyin = fopen(g_filename, "rb");
    if (!yyin) {
        fprintf(stderr, "error: cannot open %s\n", g_filename);
        return 2;
    }

    int status = 0;
    if (g_tokens_mode) {
        int kind;
        while ((kind = yylex()) != 0)
            print_token(kind);
    } else {
        status = yyparse();
    }
    fclose(yyin);
    if (status == 2)
        return 2;
    return (status || g_errors) ? 1 : 0;
}
