# From the repository root: make -C compiler all | conflicts | test | smoke | clean
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra
PARSER = bison -Wall -Werror=conflicts-sr -Werror=conflicts-rr -d -o build/parser.tab.c parser.y

.PHONY: all clean conflicts test smoke
all: build/compiler

build:
	mkdir -p build

conflicts: parser.y | build
	$(PARSER)

build/parser.tab.c build/parser.tab.h &: parser.y | build
	$(PARSER)

build/lex.yy.c: lexer.l | build
	flex -o $@ $<

build/compiler: driver.c build/parser.tab.c build/lex.yy.c build/parser.tab.h runtime.h
	$(CC) $(CPPFLAGS) -I. -Ibuild $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) $(LDLIBS) -o $@

smoke: build/compiler
	printf 'int x = 0x2A;\n' > build/smoke.c
	$< --tokens build/smoke.c > build/smoke.out
	printf '%s\n' '1:1 INT "int"' '1:5 ID "x"' "1:7 '=' \"=\"" '1:9 INT_CONST "0x2A" 42' "1:13 ';' \";\"" | cmp - build/smoke.out
	printf '@\n' > build/illegal.c
	@rc=0; $< build/illegal.c > build/illegal.out 2> build/illegal.err || rc=$$?; test "$$rc" = 1
	test ! -s build/illegal.out
	grep -F ':1:1: error:' build/illegal.err

test: build/compiler smoke
	@rc=0; $< --tokens build/illegal.c > build/tokens.out 2> build/tokens.err || rc=$$?; test "$$rc" = 1
	printf '%s\n' '1:1 ILLEGAL "@"' | cmp - build/tokens.out
	cmp build/illegal.err build/tokens.err

clean:
	rm -rf build
