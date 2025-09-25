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
};

struct Token {
    int pos;
    int len;
    char *value;
    enum TokenType type;
};

extern struct Token *tok;
extern struct Token *next_tok;

void init_lexer(char *);
void clear_lexer();
void get_next_tok();

char *stringify_token(struct Token *);
