build: src/main.c src/lexer.c src/ast.c src/parser.c
	gcc -O3 -o bin/loi src/main.c src/lexer.c src/ast.c src/parser.c -Wall -Wextra -Wpedantic -Wshadow
debug: src/main.c src/lexer.c src/ast.c src/parser.c
	NIX_HARDENING_ENABLE= gcc -g -O0 -fno-omit-frame-pointer -o bin/loi src/main.c src/lexer.c src/ast.c src/parser.c -Wall -Wextra -Wpedantic -Wshadow -DDEBUG -D'exit(n)=abort()' 
