#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "lexer.h"

extern char *source;

// Operator precedences
// Assume infix and left associative unless otherwise specified
// 1100: .
// 1000: * &                (prefix)
//  900: [] () {}
//  850: - !                (prefix)
//  800: ^                  (right associative)
//  700: << >>
//  600: * / %
//  500: + -
//  400: < > <= >=
//  350: == !=
//  300: and or
//  200: = += -= *= /= %= ^=   (right associative)
//  100: ,
char *prefix_ops[] = {"*", "&", "-", "!"};
int prefix_precs[] = {1000, 1000, 850, 850};
char *infix_ops[] = {"+", "-", "*", "/", "\%", "^", "<<", ">>", "==", "!=", "<", ">", "<=", ">=", ".", ",", "=", "+=", "-=", "*=", "/=", "\%=", "^=", "[", "(", "{", "and", "or"};
int infix_prec[] = {500, 500, 600, 600, 600, 800, 700, 700, 350, 350, 400, 400, 400, 400, 1100, 100, 200, 200, 200, 200, 200, 200, 200, 900, 900, 900, 300, 300};
int infix_right_assoc[] = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0};

int get_operator_precedence(const char *op, int is_prefix) {
    if (is_prefix) {
        int len = sizeof(prefix_ops) / sizeof(prefix_ops[0]);
        for (int i = 0; i < len; i++)
            if (!strcmp(op, prefix_ops[i]))
                return prefix_precs[i];
        return -1;
    }

    int len = sizeof(infix_ops) / sizeof(infix_ops[0]);
    for (int i = 0; i < len; i++)
        if (!strcmp(op, infix_ops[i]))
            return infix_prec[i];

    return -1;
}

int is_operator_right_assoc(const char *op) {
    int len = sizeof(infix_ops) / sizeof(infix_ops[0]);
    for (int i = 0; i < len; i++)
        if (!strcmp(op, infix_ops[i]))
            return infix_right_assoc[i];
    return 0;
}

char *builtins[] = {"void", "str", "num", "bool", "true", "false", "exit"};
int is_builtin(char *id) {
    int len = strlen(id);
    if (len > 3 && id[0] == 'i' && id[1] == 'n' && id[2] == 't') {
        for (int i = 0; i < len - 3; i++)
            if (id[i] < '0' || id[i] > '9')
                return 0;
        return 1;
    }
    for (int i = 0; i < 7; i++)
        if (!strcmp(builtins[i], id))
            return 1;
    return 0;
}

void error_unexpected_token(struct Token *t, const char *expected, int src) {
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

    char *token = stringify_token(t);
    printf("ERROR UX-TK:PARSER:%d : Unexpected %s at line %d, column %d (expected %s)\n", src, token, line, col, expected);
    free(token);
    // Print line, coloring unexpected token red
    printf("%d| ", line);
    while (index < tok->pos) {
        putchar(source[index]);
        index++;
    }
    printf("\x1b[31m");
    for (int i = 0; i < tok->len && source[index] != '\n'; i++) {
        putchar(source[index]);
        index++;
    }
    printf("\x1b[0m");
    while (source[index] && source[index] != '\n') {
        putchar(source[index]);
        index++;
    }
    putchar('\n');

    exit(1);
}

struct Expression *parse_expression(int);

struct Expression *parse_tuple() {
    get_next_tok();
    struct Expression *expr = parse_expression(0);
    if (tok->type != OP || tok->len != 1 || tok->value[0] != ')')
        error_unexpected_token(tok, "')'", 111);
    get_next_tok();

    if (expr->type != RAW_LIST) {
        return expr;
    } else {
        struct Tuple *tuple = malloc(sizeof(struct Tuple));
        tuple->content = expr->raw_list;
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = TUPLE;
        list->tuple = tuple;
        return list;
    }
}
struct Expression *parse_array() {
    get_next_tok();
    struct Expression *expr = parse_expression(0);
    if (tok->type != OP || tok->len != 1 || tok->value[0] != ']')
        error_unexpected_token(tok, "']'", 112);
    get_next_tok();

    if (expr->type != RAW_LIST) {
        struct RawList *raw_list = malloc(sizeof(struct RawList));
        raw_list->len = 1;
        raw_list->elements = malloc(sizeof(struct Expression *));
        raw_list->elements[0] = expr;
        struct Array *array = malloc(sizeof(struct Array));
        array->content = raw_list;
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = ARRAY;
        list->array = array;
        return list;
    } else {
        struct Array *array = malloc(sizeof(struct Array));
        array->content = expr->raw_list;
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = ARRAY;
        list->array = array;
        return list;
    }
    return expr;
}
struct RawList *parse_args() {
    if (tok->type == OP && tok->len == 1 && (tok->value[0] == ')' || tok->value[0] == '}'))
        return calloc(1, sizeof(struct RawList));
    struct Expression *args = parse_expression(0);
    struct RawList *args_list = malloc(sizeof(struct RawList));
    if (args->type != RAW_LIST) {
        args_list->len = 1;
        args_list->elements = malloc(sizeof(struct Expression *));
        args_list->elements[0] = args;
    } else {
        args_list = args->raw_list;
        free(args);
    }
    return args_list;
}
struct Expression *parse_expression(int min_prec) {
    if (tok->type == OP) {
        // Prefix operator
        if (tok->len > 1)
            error_unexpected_token(tok, "expression", 113);
        if (tok->value[0] == '(') {
            return parse_tuple();
        } else if (tok->value[0] == '[') {
            return parse_array();
        }
        error_unexpected_token(tok, "expression", 114);
    }
    // Single expression
    struct Expression *left = malloc(sizeof(struct Expression));
    if (tok->type == NUM) {
        left->type = NUM_LIT;
        struct NumberLiteral *num_lit = malloc(sizeof(struct NumberLiteral));
        num_lit->value = tok->value;
        left->num_lit = num_lit;
        get_next_tok();
    } else if (tok->type == STR) {
        left->type = STR_LIT;
        struct StringLiteral *str_lit = malloc(sizeof(struct StringLiteral));
        str_lit->value = tok->value;
        left->str_lit = str_lit;
        get_next_tok();
    } else if (tok->type == ID) {
        if (is_builtin(tok->value)) {
            left->type = BUILTIN;
            struct Builtin *builtin = malloc(sizeof(struct Builtin));
            builtin->name = tok->value;
            left->builtin = builtin;
            get_next_tok();
        } else {
            left->type = VAR;
            struct VariableAccess *var = malloc(sizeof(struct VariableAccess));
            var->name = tok->value;
            left->var = var;
            get_next_tok();
        }
    } else {
        // Internal error: Unknown token - parser.c
        printf("Error: Internal error UN-TK:PARSER:%d\n", tok->type);
        exit(1);
    }

    // Infix operator
    while (tok->type == OP) {
        char *op = malloc(strlen(tok->value) + 1);
        strcpy(op, tok->value);
        int prec = get_operator_precedence(op, 0);
        if (prec > min_prec) {
            if (prec != 900 && prec != 1100) {
                // Binary operator
                get_next_tok();
                struct BinaryOperation *binop = malloc(sizeof(struct BinaryOperation));
                binop->left = left;
                binop->op = op;
                binop->right = parse_expression(prec - is_operator_right_assoc(op));
                struct Expression *expr = malloc(sizeof(struct Expression));
                expr->type = BIN_OP;
                expr->bin_op = binop;
                left = expr;
            } else if (prec == 1100) {
                // Member access
                get_next_tok();
                struct MemberAccess *member = malloc(sizeof(struct MemberAccess));
                member->object = left;
                if (tok->type != ID)
                    error_unexpected_token(tok, "identifier", 115);
                member->member = tok->value;
                get_next_tok();
                struct Expression *expr = malloc(sizeof(struct Expression));
                expr->type = MEMBER;
                expr->member = member;
                left = expr;
            } else {
                // Call or index
                get_next_tok();
                if (op[0] == '[') {
                    struct IndexAccess *index = malloc(sizeof(struct IndexAccess));
                    index->object = left;
                    index->index = parse_expression(0);
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == ']')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, "]", 116);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = INDEX;
                    expr->index = index;
                    left = expr;
                } else if (op[0] == '(') {
                    struct FunctionCall *call = malloc(sizeof(struct FunctionCall));
                    call->returns_object = 0;
                    call->callee = left;
                    call->args = parse_args();
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == ')')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, ")", 117);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = CALL;
                    expr->call = call;
                    left = expr;
                } else if (op[0] == '{') {
                    struct FunctionCall *call = malloc(sizeof(struct FunctionCall));
                    call->returns_object = 1;
                    call->callee = left;
                    call->args = parse_args();
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == '}')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, "}", 118);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = CALL;
                    expr->call = call;
                    left = expr;
                }
                free(op);
            }
        } else {
            free(op);
            break;
        }
    }

    return left;
}

struct Body *parse_file() {
    struct Body *body = malloc(sizeof(struct Body));
    body->num_includes = 0;
    body->includes = NULL;
    body->num_variables = 0;
    body->variables = NULL;
    body->num_objects = 0;
    body->objects = NULL;

    body->num_lines = 1;
    body->lines = malloc(sizeof(struct Line **));
    body->lines[0] = malloc(sizeof(struct Line));
    body->lines[0]->type = EXPRESSION;
    body->lines[0]->expression = parse_expression(0);

    return body;
}
