#pragma once

enum TokenType {
    STR,
    NUM,
    KEY,
    ID,
    OP,
    LINE,
    IN,
    END,
    COMMENT,
    PATH,
};

struct Token {
    int pos;
    int len;
    char *value;
    enum TokenType type;
};

extern struct Token *tok;
// skips comments
struct Token *peek(int);
// does not skip inline comments
struct Token *peek_next();
void init_lexer(char *);
void free_lexer();
// skips comments
void get_next_tok();

char *stringify_token(struct Token *);
