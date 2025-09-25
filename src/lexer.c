#include "lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int token_index = 1;

char *source;
struct Token *tok;
struct Token *next_tok;
char *indent;

// Caller is responsible for freeing returned string
char *stringify_token(struct Token *t) {
    if (t->type == LINE)
        return strdup("newline");
    if (t->type == IN)
        return strdup("indent");
    if (t->type == END)
        return strdup("end of file");

    char *str = malloc(t->len + 3);
    sprintf(str, "'%s'", t->value);
    return str;
}

struct Token **all_tokens;
int all_tokens_len = 0;
int all_tokens_total_len = 0;

const char *keywords[] = {"if", "else", "while", "for", "return", "include"};
int is_keyword(const char *str) {
    for (int i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
        if (strcmp(str, keywords[i]) == 0)
            return 1;
    return 0;
}

const char operators[] = {')', '}', ']', ';', '(', '{', '[', '+', '-', '*', '/', '%', '=', '!', '<', '>', '^', ',', '|', ':', '.'};
int is_operator(char c) {
    for (int i = 0; i < sizeof(operators) / sizeof(operators[0]); i++)
        if (c == operators[i])
            return i;
    return -1;
}

void add_token(struct Token *t) {
    all_tokens_len++;
    if (all_tokens_len >= all_tokens_total_len) {
        all_tokens_total_len *= 2;
        all_tokens = realloc(all_tokens, all_tokens_total_len * sizeof(struct Token *));
    }
    all_tokens[(all_tokens_len - 1)] = t;
}

void clear_last_line() {
    if (all_tokens_len == 0)
        return;
    enum TokenType prev_type = all_tokens[all_tokens_len - 1]->type;
    if (prev_type == IN || prev_type == LINE) {
        while (prev_type == IN || prev_type == LINE) {
            free(all_tokens[all_tokens_len - 1]->value);
            free(all_tokens[all_tokens_len - 1]);
            all_tokens_len--;
            prev_type = all_tokens[all_tokens_len - 1]->type;
        }
    }
}

void handle_line(struct Token **token, int *i) {
    if (all_tokens_len == 0 || all_tokens[all_tokens_len - 1]->type == OP && is_operator(*(all_tokens[all_tokens_len - 1]->value)) > 4)
        return;

    (*token)->type = LINE;

    (*i)++;

    clear_last_line();

    (*token)->len = 1;
    (*token)->value = strdup("\n");

    if (indent) {
        int indent_len = strlen(indent);
        while (source[*i] && strncmp(&source[*i], indent, indent_len) == 0) {
            add_token(*token);

            *token = malloc(sizeof(struct Token));
            **token = (struct Token){0, 0, NULL, -1};

            (*token)->type = IN;
            (*token)->pos = *i;
            (*token)->len += indent_len;
            *i += indent_len;

            (*token)->value = malloc(indent_len + 1);
            memcpy((*token)->value, indent, indent_len);
            (*token)->value[(*token)->len] = '\0';
        }
    } else if (source[*i] == ' ' || source[*i] == '\t') {
        add_token(*token);

        int start = *i;
        while (source[*i] && (source[*i] == ' ' || source[*i] == '\t'))
            (*i)++;
        int len = *i - start;

        indent = malloc(len + 1);
        memcpy(indent, &source[start], len);
        indent[len] = '\0';

        *token = malloc(sizeof(struct Token));
        **token = (struct Token){0, 0, NULL, -1};

        (*token)->type = IN;
        (*token)->pos = start;
        (*token)->len = len;

        (*token)->value = malloc(len + 1);
        memcpy((*token)->value, indent, len);
        (*token)->value[len] = '\0';
    }
}

void get_tokens() {
    all_tokens = calloc(16, sizeof(struct Token *));
    all_tokens_total_len = 16;

    int i = 0;
    while (1) {
        struct Token *token = malloc(sizeof(struct Token));
        *token = (struct Token){0, 0, NULL, -1};
        while (source[i] && (source[i] == ' ' || source[i] == '\t'))
            i++;
        token->pos = i;
        token->len = 0;

        if (!source[i]) {
            *token = (struct Token){i, 0, NULL, END};
        } else if (source[i] == '#') {
            i++;
            if (source[i] == '[') {
                token->type = COMMENT;
                token->pos = i - 1;

                do i++;
                while (source[i] && source[i + 1] && !(source[i] == ']' && source[i + 1] == '#'));

                token->len = i + 2 - token->pos;
                token->value = malloc(token->len + 1);
                memcpy(token->value, &source[token->pos], token->len);
                token->value[token->len] = '\0';

                i += 2;
            } else {
                while (source[i] && source[i] != '\n')
                    i++;
                handle_line(&token, &i);
                if (token->type == -1) {
                    i++;
                    free(token);
                    continue;
                }
            }
        } else if (source[i] == '\n') {
            handle_line(&token, &i);
            if (token->type == -1) {
                i++;
                free(token);
                continue;
            }
        } else if (source[i] == '"') {
            token->type = STR;

            do i++;
            while (source[i] && source[i] != '"');
            token->len = ++i - token->pos;

            token->value = malloc(token->len + 1);
            memcpy(token->value, &source[token->pos], token->len);
            token->value[token->len] = '\0';
        } else if (('0' <= source[i] && source[i] <= '9') || source[i] == '.') {
            token->type = NUM;

            int hasDecimal = 0;
            do {
                if (source[i] == '.') hasDecimal = 1;
                i++;
            } while (source[i] && (('0' <= source[i] && source[i] <= '9') || (source[i] == '.' && !hasDecimal)));
            token->len = i - token->pos;

            if (token->len == 1 && hasDecimal) {
                token->type = OP;
                if (source[i] && source[i + 1] && source[i] == '.' && source[i + 1] == '.') {
                    token->len = 3;
                    i += 2;
                }
            }

            token->value = malloc(token->len + 1);
            memcpy(token->value, &source[token->pos], token->len);
            token->value[token->len] = '\0';
        } else if ((source[i] >= 'a' && source[i] <= 'z') || (source[i] >= 'A' && source[i] <= 'Z') || source[i] == '_') {
            token->type = ID;

            do i++;
            while (source[i] && (isalnum(source[i]) || source[i] == '_'));
            token->len = i - token->pos;

            token->value = malloc(token->len + 1);
            memcpy(token->value, &source[token->pos], token->len);
            token->value[token->len] = '\0';

            if (is_keyword(token->value))
                token->type = KEY;
            else if (strcmp(token->value, "or") == 0 || strcmp(token->value, "and") == 0)
                token->type = OP;
        } else if (is_operator(source[i]) > -1) {
            if (source[i] != '(' && source[i] != '*' && source[i] != ';')
                clear_last_line();
            token->type = OP;
            token->pos = i;

            if (is_operator(source[i]) < 7)
                i++;
            else
                do i++;
                while (source[i] && is_operator(source[i]) > 6);
            token->len = i - token->pos;

            token->value = malloc(token->len + 1);
            memcpy(token->value, &source[token->pos], token->len);
            token->value[token->len] = '\0';
        } else {
            printf("Error: Unknown character '%c' at position %d\n", source[i], i);
            exit(1);
        }
        if (token->type == END) {
            clear_last_line();
            add_token(token);
            break;
        }

        add_token(token);
    }
}

void print_tokens() {
    for (int i = 0; i < all_tokens_len; i++) {
        if (all_tokens[i]->type == IN)
            printf("  ");
        else if (all_tokens[i]->type == LINE)
            printf("\n");
        else if (all_tokens[i]->value)
            printf("%s ", all_tokens[i]->value);
    }
    printf("\n");
}

void init_lexer(char *src) {
    source = src;

    get_tokens();

    // print_tokens();

    tok = all_tokens[0];
    next_tok = all_tokens[1];
}

void clear_lexer() {
    for (int i = 0; i < all_tokens_len; i++) {
        if (all_tokens[i]->value) {
            free(all_tokens[i]->value);
        }
        free(all_tokens[i]);
    }
    free(all_tokens);

    free(indent);
}

void get_next_tok() {
    token_index++;
    tok = next_tok;
    next_tok = all_tokens[token_index];
}
