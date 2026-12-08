build: src/main.c src/lexer.c src/ast.c src/parser.c
	mkdir -p bin
	gcc -O3 -o bin/loi -lm src/main.c src/lexer.c src/ast.c src/parser.c src/file_handler.c src/interpreter.c -Wall -Wextra -Wpedantic -Wshadow
debug: src/main.c src/lexer.c src/ast.c src/parser.c
	mkdir -p bin
	NIX_HARDENING_ENABLE= gcc -g -O0 -fno-omit-frame-pointer -o bin/loi -lm src/main.c src/lexer.c src/ast.c src/parser.c src/file_handler.c src/interpreter.c -Wall -Wextra -Wpedantic -Wshadow -DDEBUG -D'exit(n)=abort()'
install:
	install -Dm755 bin/loi "$(out)/bin/loi"
