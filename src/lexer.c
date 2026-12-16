#include "lexer.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int token_index = 1;

char *source;
struct Token *tok;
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

void error_missing_path(struct Token *t) {
    // Find line and column
    int line = 1;
    int index = 0;
    int col = 1;
    for (int i = 0; i < t->pos; i++) {
        if (source[i] == '\n') {
            line++;
            col = 1;
            index = i + 1;
        } else {
            col++;
        }
    }

    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Missing file path at line %d, column %d (expected file path)\n", line, col + t->len);
    // Print line, coloring unexpected tokens red
    fprintf(stderr, "       \x1b[36m%d\x1b[0m | \x1b[1m", line);
    while (index < t->pos && (source[index] == ' ' || source[index] == '\t'))
        index++;
    while (index < t->pos) {
        fputc(source[index], stderr);
        index++;
    }
    fprintf(stderr, "\x1b[31m");
    for (int i = 0; i <= t->len && source[index] != '\n'; i++) {
        fputc(source[index], stderr);
        index++;
    }
    while (source[index] && (source[index] == ' ' || source[index] == '\t')) {
        fputc(source[index], stderr);
        index++;
    }
    if (source[index] == '\n') {
        fputc(source[index], stderr);
        index++;
    }
    fprintf(stderr, "\x1b[0;1m");
    while (source[index] && source[index] != '\n') {
        fputc(source[index], stderr);
        index++;
    }
    fprintf(stderr, "\n\x1b[22m");

    exit(1);
}

struct Token **all_tokens;
int all_tokens_len = 0;
int all_tokens_total_len = 0;

const char *keywords[] = {"if", "else", "while", "for", "return", "break", "continue", "include"};
int is_keyword(const char *str) {
    for (unsigned int i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
        if (strcmp(str, keywords[i]) == 0)
            return 1;
    return 0;
}

const char operators[] = {')', '}', ']', ';', '(', '{', '[', '+', '-', '*', '/', '%', '=', '!', '<', '>', '^', ',', '|', ':', '.', '?', '&', '~'};
int is_operator(char c) {
    for (unsigned int i = 0; i < sizeof(operators) / sizeof(operators[0]); i++)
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
    if (all_tokens_len == 0) return;
    struct Token *last_tok = all_tokens[all_tokens_len - 1];
    if (last_tok->type == OP && is_operator(*(last_tok->value)) > 4 && !(last_tok->len == 2 && ((last_tok->value[0] == '=' && last_tok->value[1] == '>') || (last_tok->value[0] == '.' && last_tok->value[1] == '*'))) && strcmp(last_tok->value, "?"))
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
                if (token->type == (enum TokenType) - 1) {
                    i++;
                    free(token);
                    continue;
                }
            }
        } else if (source[i] == '\n') {
            handle_line(&token, &i);
            if (token->type == (enum TokenType) - 1) {
                i++;
                free(token);
                continue;
            }
        } else if (source[i] == '"') {
            token->type = STR;

            token->value = malloc(8);
            token->value[0] = '"';
            uint32_t buf = 8;
            uint32_t len = 1;
            i++;
            while (source[i] && source[i] != '"') {
                if (source[i] && source[i + 1] && source[i] == '\\') {
                    i++;
                    switch (source[i]) {
                        case '\\': token->value[len] = '\\'; break;
                        case '"': token->value[len] = '"'; break;
                        case 'n': token->value[len] = '\n'; break;
                        case 'a': token->value[len] = '\a'; break;
                        case 'b': token->value[len] = '\b'; break;
                        case 'f': token->value[len] = '\f'; break;
                        case 'r': token->value[len] = '\r'; break;
                        case 't': token->value[len] = '\t'; break;
                        case 'v': token->value[len] = '\v'; break;
                        case 'e': token->value[len] = '\x1b'; break;
                        default: token->value[len] = source[i];
                    }
                } else token->value[len] = source[i];
                len++;
                i++;
                if (len + 1 >= buf) token->value = realloc(token->value, buf *= 2);
            }
            token->len = ++i - token->pos;
            token->value[len] = '"';
            token->value[len + 1] = '\0';
        } else if (('0' <= source[i] && source[i] <= '9') || source[i] == '.') {
            token->type = NUM;

            int hasDecimal = 0;
            do {
                hasDecimal |= source[i] == '.';
                i++;
            } while (source[i] && (('0' <= source[i] && source[i] <= '9') || (!hasDecimal && source[i] == '.' && !(source[i + 1] && source[i + 1] == '.'))));
            token->len = i - token->pos;

            if (token->len == 1 && hasDecimal) {
                token->type = OP;
                if (source[i] && (source[i] == '.' || source[i] == '*')) {
                    token->len = 2;
                    i++;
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

            if (is_keyword(token->value)) {
                token->type = KEY;
                if (strcmp(token->value, "include") == 0) {
                    add_token(token);
                    token = malloc(sizeof(struct Token));
                    *token = (struct Token){0, 0, NULL, -1};
                    while (source[i] && (source[i] == ' ' || source[i] == '\t'))
                        i++;
                    token->pos = i;
                    while (source[i] && (isalnum(source[i]) || source[i] == '_' || source[i] == '/' || source[i] == '.' || source[i] == '-'))
                        i++;
                    if (source[i] == '.' && source[i + 1] && source[i + 1] == 'l' && source[i + 2] && source[i + 2] == 'o' && source[i + 3] && source[i + 3] == '3')
                        i += 4;
                    token->len = i - token->pos;

                    if (token->len == 0)
                        error_missing_path(all_tokens[all_tokens_len - 1]);

                    token->value = malloc(token->len + 1);
                    memcpy(token->value, &source[token->pos], token->len);
                    token->value[token->len] = '\0';
                    token->type = PATH;
                }
            } else if (strcmp(token->value, "or") == 0 || strcmp(token->value, "and") == 0) {
                token->type = OP;
            }
        } else if (is_operator(source[i]) > -1) {
            if (source[i] != '(' && source[i] != '*' && source[i] != ';')
                clear_last_line();
            token->type = OP;
            token->pos = i;

            if (is_operator(source[i]) < 7 || source[i] == '?')
                i++;
            else
                do i++;
                while (source[i] && is_operator(source[i]) > 6);
            token->len = i - token->pos;

            token->value = malloc(token->len + 1);
            memcpy(token->value, &source[token->pos], token->len);
            token->value[token->len] = '\0';
        } else {
            // Unknown character - error
            // Find line and column
            int line = 1;
            int index = 0;
            int col = 1;
            for (int j = 0; j < token->pos; j++) {
                if (source[j] == '\n') {
                    line++;
                    col = 1;
                    index = j + 1;
                } else {
                    col++;
                }
            }

            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Unknown character \x1b[31m%c\x1b[0m at line %d, column %d\n", source[i], line, col);
            // Print line, coloring unexpected token red
            fprintf(stderr, "       \x1b[36m%d\x1b[0m | \x1b[1m", line);
            while (index < i && (source[index] == ' ' || source[index] == '\t'))
                index++;
            while (index < i) {
                putchar(source[index]);
                index++;
            }
            fprintf(stderr, "\x1b[31m");
            putchar(source[index]);
            index++;
            fprintf(stderr, "\x1b[0;1m");
            while (source[index] && source[index] != '\n') {
                putchar(source[index]);
                index++;
            }
            fprintf(stderr, "\n\x1b[22m");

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
    all_tokens_len = 0;
    all_tokens_total_len = 0;
    indent = NULL;
    token_index = 1;

    get_tokens();

    // print_tokens();

    tok = all_tokens[0];
}

void free_lexer() {
    for (int i = 0; i < all_tokens_len; i++) {
        if (all_tokens[i]->value) {
            free(all_tokens[i]->value);
        }
        free(all_tokens[i]);
    }
    free(all_tokens);

    free(indent);
}

struct Token *peek(int n) {
    if (n < 0) return all_tokens[token_index + n - 1];
    for (int i = 0; i < n - 1; i++)
        if (all_tokens[token_index + i]->type == COMMENT)
            n++;
    return all_tokens[token_index + n - 1];
}
struct Token *peek_next() {
    return all_tokens[token_index];
}

void get_next_tok() {
    tok = all_tokens[token_index];
    token_index++;
    while (tok->type == COMMENT) {
        tok = all_tokens[token_index];
        token_index++;
    }
}
