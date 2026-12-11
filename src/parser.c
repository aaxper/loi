#include "parser.h"

#include <stdbit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "lexer.h"
#include "interpreter.h"

extern char *source;

extern int argc;
extern char **argv;

int global_counter = 0;

// Operator precedences
// Assume infix and left associative unless otherwise specified
// 2000: .
// 1200: [] () {}
// 1100: - !                          (prefix)
// 1000: ^                            (right associative)
//  900: << >>
//  800: * / %
//  700: + -
//  600: ..
//  500: < > <= >=
//  400: == !=
//  300: and or
//  200: -> => = += -= *= /= %= ^=    (right associative)
//  100: :                            (right associative)
//    1: ,
// plus some others that are in the docs but i dont feel like adding to the list
char *prefix_ops[] = {"*", "&", "-", "!"};
int prefix_precs[] = {1300, 1300, 1100, 1100};
char *infix_ops[] = {"..", "+", "-", "*", "/", "%", "^", "<<", ">>", "==", "!=", "<", ">", "<=", ">=", ".", ",", ":", "=", "+=", "-=", "*=", "/=", "%=", "^=", "->", "=>", "[", "(", "{", "and", "or", ".*", "?", "&", "|", "~"};
int infix_prec[] = {600, 700, 700, 800, 800, 800, 1000, 900, 900, 400, 400, 500, 500, 500, 500, 2000, 1, 100, 200, 200, 200, 200, 200, 200, 200, 200, 200, 1200, 1200, 1200, 300, 300, 2000, 2000, 550, 550, 550};
int infix_right_assoc[] = {0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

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

char *builtins[] = {"string", "num", "void", "type", "bool", "argv", "true", "false"};
int is_builtin(char *id) {
    int len = strlen(id);
    // Check for "int" or "uint" followed by digits
    if ((strncmp(id, "int", 3) == 0 && len > 3) || (strncmp(id, "uint", 4) == 0 && len > 4)) {
        int start = (id[0] == 'u') ? 4 : 3;
        for (int i = start; i < len; i++) {
            if (id[i] < '0' || id[i] > '9')
                return 0;
        }
        return 1;
    }
    int builtins_len = sizeof(builtins) / sizeof(builtins[0]);
    for (int i = 0; i < builtins_len; i++)
        if (!strcmp(builtins[i], id))
            return 1;
    return 0;
}

void error_unexpected_token(struct Token *t, const char *expected) {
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
    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Unexpected \x1b[31m%.*s\x1b[0m at line %d, column %d (expected %s)\n", t->len, source + t->pos, line, col, expected);
    free(token);
    // Print line, coloring unexpected token red
    fprintf(stderr, "       \x1b[36m%d\x1b[0m | \x1b[1m", line);
    while (index < t->pos && (source[index] == ' ' || source[index] == '\t'))
        index++;
    while (index < t->pos) {
        fputc(source[index], stderr);
        index++;
    }
    fprintf(stderr, "\x1b[31m");
    for (int i = 0; i < t->len && source[index] != '\n'; i++) {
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

struct Expression *parse_expression(int, struct Body *body, int indent_depth);
void maybe_consume_newline(int);

struct Expression *parse_tuple(struct Body *body, int indent_depth) {
    int beginning = tok->pos;
    get_next_tok();
    if (tok->type == OP && tok->len == 1 && tok->value[0] == ')') {
        // Empty tuple
        struct RawList *raw_list = malloc(sizeof(struct RawList));
        raw_list->len = 0;
        raw_list->elements = NULL;
        struct Tuple *tuple = malloc(sizeof(struct Tuple));
        tuple->content = raw_list;
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = TUPLE;
        list->tuple = tuple;
        list->start_pos = beginning;
        list->end_pos = tok->pos;
        get_next_tok();
        return list;
    }
    struct Expression *expr = parse_expression(0, body, indent_depth);
    if (tok->type != OP || tok->len != 1 || tok->value[0] != ')')
        error_unexpected_token(tok, "')'");
    int end = tok->pos;
    get_next_tok();

    if (expr->type != RAW_LIST) {
        return expr;
    } else {
        struct Tuple *tuple = malloc(sizeof(struct Tuple));
        tuple->content = expr->raw_list;
        free(expr);
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = TUPLE;
        list->tuple = tuple;
        list->start_pos = beginning;
        list->end_pos = end;
        return list;
    }
}
struct Expression *parse_array(struct Body *body, int indent_depth) {
    int beginning = tok->pos;
    get_next_tok();
    if (tok->type == OP && tok->len == 1 && tok->value[0] == ']') {
        // Empty array
        struct RawList *raw_list = malloc(sizeof(struct RawList));
        raw_list->len = 0;
        raw_list->elements = NULL;
        struct Array *array = malloc(sizeof(struct Array));
        array->content = raw_list;
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = ARRAY;
        list->array = array;
        list->start_pos = beginning;
        list->end_pos = tok->pos;
        get_next_tok();
        return list;
    }
    struct Expression *expr = parse_expression(0, body, indent_depth);
    if (tok->type != OP || tok->len != 1 || tok->value[0] != ']')
        error_unexpected_token(tok, "']'");
    int end = tok->pos;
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
        list->start_pos = beginning;
        list->end_pos = end;
        return list;
    } else {
        struct Array *array = malloc(sizeof(struct Array));
        array->content = expr->raw_list;
        free(expr);
        struct Expression *list = malloc(sizeof(struct Expression));
        list->type = ARRAY;
        list->array = array;
        list->start_pos = beginning;
        list->end_pos = end;
        return list;
    }
}
struct RawList *parse_args(struct Body *body) {
    if (tok->type == OP && tok->len == 1 && (tok->value[0] == ')' || tok->value[0] == '}'))
        return calloc(1, sizeof(struct RawList));
    struct Expression *args = parse_expression(0, body, 0);
    struct RawList *args_list;
    if (args->type != RAW_LIST) {
        args_list = malloc(sizeof(struct RawList));
        args_list->len = 1;
        args_list->elements = malloc(sizeof(struct Expression *));
        args_list->elements[0] = args;
    } else {
        args_list = args->raw_list;
        free(args);
    }
    return args_list;
}
// Pratt parser
struct Expression *parse_expression(int min_prec, struct Body *body, int indent_depth) {
    struct Expression *left = malloc(sizeof(struct Expression));
    left->start_pos = tok->pos;
    if (tok->type == OP) {
        // Prefix operator
        if (tok->len > 1)
            error_unexpected_token(tok, "expression");
        if (tok->value[0] == '(') {
            free(left);
            left = parse_tuple(body, indent_depth);
        } else if (tok->value[0] == '[') {
            free(left);
            left = parse_array(body, indent_depth);
        } else if (tok->value[0] == '-') {
            int prec = get_operator_precedence(tok->value, 1);
            get_next_tok();
            struct BinaryOperation *binop = malloc(sizeof(struct BinaryOperation));
            binop->op = malloc(2);
            strcpy(binop->op, "-");
            struct NumberLiteral *num_lit = malloc(sizeof(struct NumberLiteral));
            num_lit->value = 0;
            left->type = NUM_LIT;
            left->num_lit = num_lit;
            left->end_pos = left->start_pos;
            binop->left = left;
            struct Expression *right = parse_expression(prec, body, indent_depth);
            binop->right = right;
            struct Expression *expr = malloc(sizeof(struct Expression));
            expr->type = BIN_OP;
            expr->bin_op = binop;
            expr->start_pos = left->start_pos;
            expr->end_pos = right->end_pos;
            left = expr;
        } else if (tok->value[0] == '!') {
            int prec = get_operator_precedence(tok->value, 1);
            get_next_tok();
            struct BinaryOperation *binop = malloc(sizeof(struct BinaryOperation));
            binop->op = malloc(3);
            strcpy(binop->op, "==");
            struct NumberLiteral *num_lit = malloc(sizeof(struct NumberLiteral));
            num_lit->value = 0;
            left->type = NUM_LIT;
            left->num_lit = num_lit;
            left->start_pos = left->start_pos;
            left->end_pos = left->start_pos;
            binop->left = left;
            struct Expression *right = parse_expression(prec, body, indent_depth);
            binop->right = right;
            struct Expression *expr = malloc(sizeof(struct Expression));
            expr->type = BIN_OP;
            expr->bin_op = binop;
            expr->start_pos = left->start_pos;
            expr->end_pos = right->end_pos;
            left = expr;
        } else {
            error_unexpected_token(tok, "expression");
        }
    } else if (tok->type == NUM) {
        left->type = NUM_LIT;
        left->end_pos = tok->pos + tok->len - 1;
        struct NumberLiteral *num_lit = malloc(sizeof(struct NumberLiteral));
        num_lit->value = atof(tok->value);
        left->num_lit = num_lit;
        get_next_tok();
    } else if (tok->type == STR) {
        left->type = STR_LIT;
        left->end_pos = tok->pos + tok->len - 1;
        struct StringLiteral *str_lit = malloc(sizeof(struct StringLiteral));
        uint32_t size = strlen(tok->value) - 2;
        str_lit->value = malloc(stdc_bit_ceil(size + 1) * sizeof(char));
        strncpy(str_lit->value, tok->value + 1, size);
        str_lit->value[size] = '\0';
        left->str_lit = str_lit;
        get_next_tok();
    } else if (tok->type == ID) {
        if (is_builtin(tok->value)) {
            if (!strcmp(tok->value, "void")) {
                left->type = VOID;
                left->end_pos = tok->pos + tok->len - 1;
            } else if (!strcmp(tok->value, "bool")) {
                left->type = NUM_LIT;
                left->end_pos = tok->pos + tok->len - 1;
                left->num_lit = malloc(sizeof(struct NumberLiteral));
                left->num_lit->value = 0;
            } else if (!strcmp(tok->value, "num")) {
                left->type = NUM_LIT;
                left->end_pos = tok->pos + tok->len - 1;
                left->num_lit = malloc(sizeof(struct NumberLiteral));
                left->num_lit->value = 0;
            } else if (!strcmp(tok->value, "false")) {
                left->type = NUM_LIT;
                left->end_pos = tok->pos + tok->len - 1;
                left->num_lit = malloc(sizeof(struct NumberLiteral));
                left->num_lit->value = 0;
            } else if (!strcmp(tok->value, "true")) {
                left->type = NUM_LIT;
                left->end_pos = tok->pos + tok->len - 1;
                left->num_lit = malloc(sizeof(struct NumberLiteral));
                left->num_lit->value = 1;
            } else if (!strcmp(tok->value, "string")) {
                left->type = STR_LIT;
                left->end_pos = tok->pos + tok->len - 1;
                left->str_lit = malloc(sizeof(struct StringLiteral));
                left->str_lit->value = strdup("");
            } else if (!strcmp(tok->value, "argv")) {
                left->type = ARRAY;
                left->end_pos = tok->pos + tok->len - 1;
                left->array = malloc(sizeof(struct Array));
                left->array->content = malloc(sizeof(struct RawList));
                left->array->content->len = argc - 1;
                left->array->content->elements = malloc(stdc_bit_ceil((uint64_t)argc - 1) * sizeof(struct Expression));
                for (int i = 0; i < argc - 1; i++) {
                    left->array->content->elements[i] = malloc(sizeof(struct Expression));
                    left->array->content->elements[i]->type = STR_LIT;
                    left->array->content->elements[i]->str_lit = malloc(sizeof(struct StringLiteral));
                    uint64_t len = strlen(argv[i + 1]) + 1;
                    left->array->content->elements[i]->str_lit->value = malloc(len);
                    memcpy(left->array->content->elements[i]->str_lit->value, argv[i + 1], len);
                }
            } else {
                left->type = BUILTIN;
                left->end_pos = tok->pos + tok->len - 1;
                struct Builtin *builtin = malloc(sizeof(struct Builtin));
                builtin->name = strdup(tok->value);
                left->builtin = builtin;
            }
            get_next_tok();
        } else {
            left->type = VAR;
            left->end_pos = tok->pos + tok->len - 1;
            struct VariableAccess *var = malloc(sizeof(struct VariableAccess));
            var->name = strdup(tok->value);
            var->cache_idx = -1;
            cache_var(body, var);
            left->var = var;
            get_next_tok();
        }
    } else {
        error_unexpected_token(tok, "expression");
    }
    // Infix or postfix operator
    while (tok->type == OP) {
        char *op = malloc(tok->len + 1);
        strcpy(op, tok->value);
        int prec = get_operator_precedence(op, 0);
        if (prec > min_prec) {
            if (prec == 2000) {
                // Member access or refection query
                if (tok->len == 2 || tok->value[0] == '?') {
                    // Reflection query
                    struct Query *query = malloc(sizeof(struct Query));
                    query->target = left;
                    query->all = tok->len == 2;
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = QUERY;
                    expr->query = query;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = tok->pos + tok->len - 1;
                    get_next_tok();
                    free(op);
                    left = expr;
                } else {
                    // Member access
                    get_next_tok();
                    free(op);
                    struct MemberAccess *member = malloc(sizeof(struct MemberAccess));
                    member->object = left;
                    member->is_direct = tok->type == ID;
                    member->member = parse_expression(2000, body, indent_depth);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = MEMBER;
                    expr->member = member;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = tok->pos + tok->len - 1;
                    left = expr;
                }
            } else if (prec == 200) {
                // Assignment or lambda
                if (tok->len == 1 || op[1] == '=') {
                    // Assignment
                    get_next_tok();
                    struct Assignment *assignment = malloc(sizeof(struct Assignment));
                    assignment->target = left;
                    assignment->op = op;
                    assignment->value = parse_expression(200 - is_operator_right_assoc(op), body, indent_depth);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = ASSIGNMENT;
                    expr->assignment = assignment;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = assignment->value->end_pos;
                    left = expr;
                    if (assignment->target->type == VAR && cache_var(body, assignment->target->var) == NULL) {
                        if (body->num_variables % 8 == 0)
                            body->variables = realloc(body->variables, (body->num_variables + 8) * sizeof(struct Variable *));
                        struct Variable *var = malloc(sizeof(struct Variable));
                        var->is_private = true;
                        var->name = strdup(assignment->target->var->name);
                        var->value = malloc(sizeof(struct Expression));
                        var->value->type = VOID;
                        body->variables[body->num_variables++] = var;
                    } else if (assignment->target->type == RAW_LIST || assignment->target->type == TUPLE) {
                        struct RawList *list;
                        if (assignment->target->type == RAW_LIST) list = assignment->target->raw_list;
                        else if (assignment->target->type == TUPLE) list = assignment->target->tuple->content;
                        for (int i = 0; i < list->len; i++) {
                            if (list->elements[i]->type == VAR  && cache_var(body, list->elements[i]->var) == NULL) {
                                if (body->num_variables % 8 == 0)
                                    body->variables = realloc(body->variables, (body->num_variables + 8) * sizeof(struct Variable *));
                                struct Variable *var = malloc(sizeof(struct Variable));
                                var->is_private = true;
                                var->name = strdup(list->elements[i]->var->name);
                                var->value = malloc(sizeof(struct Expression));
                                var->value->type = VOID;
                                body->variables[body->num_variables++] = var;
                            }
                        }
                    }
                } else {
                    // Lambda
                    free(op);

                    int is_inline = tok->value[0] == '-';
                    // Store token in case an error needs to be emitted on it
                    struct Token *lambda_tok = tok;
                    get_next_tok();

                    struct Object *obj = calloc(1, sizeof(struct Object));

                    // Name lambda globally unique index, which is a number (and thus an illegal name), to prevent name clashes
                    // 11 characters can fit any 32-bit integer plus null terminator
                    obj->name = malloc(11);
                    snprintf(obj->name, 11, "%d", global_counter++);

                    if (left->type != RAW_LIST && left->type != TUPLE && left->type != VAR) {
                        struct Token *error_tok = malloc(sizeof(struct Token));
                        *error_tok = (struct Token){left->start_pos, left->end_pos - left->start_pos + 1, tok->value - left->start_pos + tok->pos, -1};
                        error_unexpected_token(error_tok, "lambda parameter list");
                    }

                    if (is_inline) {
                        obj->body = calloc(1, sizeof(struct Body));
                        obj->body->owner = body;
                        obj->body->num_lines = 1;
                        obj->body->lines = malloc(sizeof(struct Line *));
                        struct Line *line = malloc(sizeof(struct Line));
                        line->type = RETURN;
                        struct Return *ret = malloc(sizeof(struct Return));
                        ret->value = parse_expression(0, obj->body, indent_depth);
                        line->return_stmt = ret;
                        obj->body->lines[0] = line;
                    } else {
                        maybe_consume_newline(1);
                        obj->body = parse_body(indent_depth + 1, body);
                    }

                    // Parse args for lambda from expression
                    // This is a hacky way to do it but anything else is more effort than I feel like putting into this
                    int start_pos = left->start_pos;
                    struct RawList *args_list;
                    if (left->type == TUPLE) {
                        args_list = left->tuple->content;
                        free(left->tuple);
                        free(left);
                    } else if (left->type == RAW_LIST) {
                        args_list = left->raw_list;
                        free(left);
                    } else {
                        args_list = malloc(sizeof(struct RawList));
                        args_list->len = 1;
                        args_list->elements = malloc(sizeof(struct Expression *));
                        args_list->elements[0] = left;
                    }
                    obj->num_args = args_list->len;
                    obj->params = malloc(sizeof(struct Variable *) * args_list->len);
                    for (int i = 0; i < args_list->len; i++) {
                        if (args_list->elements[i]->type != VAR) error_unexpected_token(lambda_tok, "variable in arg list");
                        struct Variable *var = malloc(sizeof(struct Variable));
                        var->is_private = 0;
                        var->is_variadic = 0;
                        var->name = args_list->elements[i]->var->name;
                        args_list->elements[i]->var->name = NULL;
                        var->value = malloc(sizeof(struct Expression));
                        var->value->type = VOID;
                        struct VariableAccess *param = malloc(sizeof(struct VariableAccess));
                        param->cache_idx = -1;
                        param->name = var->name;
                        cache_var(obj->body, param);
                        if (obj->body->num_variables % 8 == 0)
                            obj->body->variables = realloc(obj->body->variables, (obj->body->num_variables + 8) * sizeof(struct Variable *));
                        obj->body->variables[obj->body->num_variables++] = var;
                        obj->body->cache_vals[param->cache_idx] = var;
                        obj->params[i] = param;
                        free_expr(args_list->elements[i]);
                    }
                    free(args_list->elements);
                    free(args_list);

                    body->objects = realloc(body->objects, (body->num_objects + 1) * sizeof(struct Object *));
                    body->objects[body->num_objects] = obj;
                    body->num_objects++;

                    if (body->num_variables % 8 == 0)
                        body->variables = realloc(body->variables, (body->num_variables + 8) * sizeof(struct Variable *));
                    struct Variable *lambda_var = malloc(sizeof(struct Variable));
                    lambda_var->is_private = true;
                    lambda_var->is_variadic = false;
                    lambda_var->name = strdup(obj->name);
                    lambda_var->value = malloc(sizeof(struct Expression));
                    lambda_var->value->type = OBJECT;
                    lambda_var->value->object = duplicate_obj(obj);
                    body->variables[body->num_variables++] = lambda_var;

                    left = malloc(sizeof(struct Expression));
                    left->type = VAR;
                    left->var = malloc(sizeof(struct VariableAccess));
                    left->var->name = strdup(obj->name);
                    left->var->cache_idx = -1;
                    cache_var(body,left->var);
                    left->start_pos = start_pos;
                    left->end_pos = tok->pos + tok->len - 1;
                }
            } else if (prec == 1200) {
                // Call or index
                get_next_tok();
                if (op[0] == '[') {
                    struct IndexAccess *index = malloc(sizeof(struct IndexAccess));
                    index->object = left;
                    index->index = parse_expression(0, body, indent_depth);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = INDEX;
                    expr->index = index;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = tok->pos + tok->len - 1;
                    left = expr;
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == ']')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, "]");
                } else if (op[0] == '(') {
                    struct FunctionCall *call = malloc(sizeof(struct FunctionCall));
                    call->callee = left;
                    call->args = parse_args(body);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = CALL;
                    expr->call = call;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = tok->pos + tok->len - 1;
                    left = expr;
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == ')')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, ")");
                } else if (op[0] == '{') {
                    struct VirtualCall *virtual_call = malloc(sizeof(struct VirtualCall));
                    virtual_call->callee = left;
                    virtual_call->args = parse_args(body);
                    struct Expression *expr = malloc(sizeof(struct Expression));
                    expr->type = VIRTUAL_CALL;
                    expr->virtual_call = virtual_call;
                    expr->start_pos = left->start_pos;
                    expr->end_pos = tok->pos + tok->len - 1;
                    left = expr;
                    if (tok->type == OP && tok->len == 1 && tok->value[0] == '}')
                        get_next_tok();
                    else
                        error_unexpected_token(tok, "}");
                }
                free(op);
            } else if (prec == 1) {
                // Comma (raw list)
                free(op);
                struct RawList *raw_list;
                raw_list = malloc(sizeof(struct RawList));
                raw_list->len = 1;
                raw_list->elements = malloc(sizeof(struct Expression *));
                raw_list->elements[0] = left;
                int buf = 1;
                while (tok->type == OP && tok->len == 1 && tok->value[0] == ',') {
                    get_next_tok();
                    struct Expression *next = parse_expression(2, body, indent_depth);
                    if (raw_list->len == buf) raw_list->elements = realloc(raw_list->elements, (buf *= 2) * sizeof(struct Expression *));
                    raw_list->elements[raw_list->len] = next;
                    raw_list->len++;
                }
                struct Expression *expr = malloc(sizeof(struct Expression));
                expr->type = RAW_LIST;
                expr->raw_list = raw_list;
                expr->start_pos = left->start_pos;
                expr->end_pos = raw_list->elements[raw_list->len - 1]->end_pos;
                left = expr;
            } else {
                // Binary operator
                get_next_tok();
                struct BinaryOperation *binop = malloc(sizeof(struct BinaryOperation));
                binop->left = left;
                binop->op = op;
                binop->right = parse_expression(prec - is_operator_right_assoc(op), body, indent_depth);
                struct Expression *expr = malloc(sizeof(struct Expression));
                expr->type = BIN_OP;
                expr->bin_op = binop;
                expr->start_pos = left->start_pos;
                expr->end_pos = binop->right->end_pos;
                left = expr;
            }
        } else {
            free(op);
            break;
        }
    }

    return left;
}

// Determines if the current line is the beginning of an object definition
int is_obj_def() {
    if (tok->type == ID && (peek(1)->type == ID || peek(1)->type == LINE || (peek(1)->type == OP && peek(1)->len == 1 && (peek(1)->value[0] == '|' || peek(1)->value[0] == ';'))))
        return 1;
    if (tok->type == OP && tok->len == 1 && tok->value[0] == '(' && peek(1)->type == ID) {
        struct Token *next = peek(2);
        if (next->type == OP && next->len == 1 && strcmp(next->value, ")") == 0) {
            next = peek(3);
            if (next->type == ID || next->type == LINE || (next->type == OP && next->len == 1 && (peek(1)->value[0] == '|' || peek(1)->value[0] == ';')))
                return 1;
        }
    }
    return 0;
}
void maybe_consume_newline(int consume_newline) {
    if (consume_newline) {
        if (tok->type != LINE && tok->type != END) {
            error_unexpected_token(tok, "newline");
        }
        if (tok->type != END)
            get_next_tok();
    }
}

void parse_into_body(int, struct Body *);

bool is_else(int indent) {
    for (int i = 0; i < indent; i++) if (peek(i)->type != IN) return false;
    struct Token *t = peek(indent);
    return t->type == KEY && strcmp(t->value, "else") == 0;
}

struct Line *parse_line(int indent, struct Body *body, int consume_newline) {
    if (tok->type == KEY) {
        if (strcmp(tok->value, "return") == 0) {
            // Return statement
            struct Line *line = malloc(sizeof(struct Line));
            line->type = RETURN;
            struct Return *ret = malloc(sizeof(struct Return));
            get_next_tok();
            if (tok->type != LINE && tok->type != END) ret->value = parse_expression(0, body, indent);
            else ret->value = NULL;
            line->return_stmt = ret;
            maybe_consume_newline(consume_newline);
            return line;
        } else if (strcmp(tok->value, "break") == 0) {
            // Break statement
            struct Line *line = malloc(sizeof(struct Line));
            line->type = BREAK;
            get_next_tok();
            maybe_consume_newline(consume_newline);
            return line;
        } else if (strcmp(tok->value, "continue") == 0) {
            // Continue statement
            struct Line *line = malloc(sizeof(struct Line));
            line->type = CONTINUE;
            get_next_tok();
            maybe_consume_newline(consume_newline);
            return line;
        } else if (strcmp(tok->value, "include") == 0) {
            // Include statement
            get_next_tok();
            if (tok->type != PATH)
                error_unexpected_token(tok, "file name");
            char *include_name = strdup(tok->value);
            get_next_tok();
            maybe_consume_newline(consume_newline);
            if (body->num_includes % 8 == 0)
                body->includes = realloc(body->includes, (body->num_includes + 8) * sizeof(char *));
            body->includes[body->num_includes] = include_name;
            body->num_includes++;
            return NULL;
        } else if (strcmp(tok->value, "if") == 0) {
            // If statement
            struct Line *line = malloc(sizeof(struct Line));
            line->type = IF;
            struct IfStatement *if_stmt = malloc(sizeof(struct IfStatement));
            get_next_tok();
            if_stmt->condition = parse_expression(0, body, indent);
            if (tok->type != LINE)
                error_unexpected_token(tok, "newline");
            get_next_tok();
            if_stmt->body = parse_body(indent + 1, body);
            struct IfElse *if_else = malloc(sizeof(struct IfElse));
            if_else->num_branches = 1;
            if_else->branches = malloc(sizeof(struct IfStatement *));
            if_else->branches[0] = if_stmt;
            // Find branches
            while (is_else(indent)) {
                for (int i = 0; i <= indent; i++) get_next_tok();
                if (tok->type == KEY && strcmp(tok->value, "if") == 0) {
                    // Else if branch
                    if_stmt = malloc(sizeof(struct IfStatement));
                    get_next_tok();
                    if_stmt->condition = parse_expression(0, body, indent);
                    if (tok->type != LINE)
                        error_unexpected_token(tok, "newline");
                    get_next_tok();
                    if_stmt->body = parse_body(indent + 1, body);
                    if_else->branches = realloc(if_else->branches, (if_else->num_branches + 1) * sizeof(struct IfStatement *));
                    if_else->branches[if_else->num_branches] = if_stmt;
                    if_else->num_branches++;
                } else {
                    // Final else branch
                    if_stmt = malloc(sizeof(struct IfStatement));
                    struct NumberLiteral *num_lit = malloc(sizeof(struct NumberLiteral));
                    num_lit->value = 1;
                    struct Expression *cond = malloc(sizeof(struct Expression));
                    cond->type = NUM_LIT;
                    cond->num_lit = num_lit;
                    if_stmt->condition = cond;
                    if (tok->type != LINE)
                        error_unexpected_token(tok, "newline");
                    get_next_tok();
                    if_stmt->body = parse_body(indent + 1, body);
                    if_else->branches = realloc(if_else->branches, (if_else->num_branches + 1) * sizeof(struct IfStatement *));
                    if_else->branches[if_else->num_branches] = if_stmt;
                    if_else->num_branches++;
                    break;
                }
            }
            line->if_else = if_else;
            return line;
        } else if (strcmp(tok->value, "while") == 0) {
            struct Line *line = malloc(sizeof(struct Line));
            line->type = WHILE;
            struct While *while_loop = malloc(sizeof(struct While));
            get_next_tok();
            while_loop->condition = parse_expression(0, body, indent);
            if (tok->type != LINE)
                error_unexpected_token(tok, "newline");
            get_next_tok();
            while_loop->body = parse_body(indent + 1, body);
            line->while_loop = while_loop;
            return line;
        } else if (strcmp(tok->value, "for") == 0) {
            struct Line *line = malloc(sizeof(struct Line));
            line->type = FOR;
            struct For *for_loop = malloc(sizeof(struct For));
            get_next_tok();
            struct Expression *iterator = parse_expression(0, body, indent);
            if (iterator->type != BIN_OP || strcmp(iterator->bin_op->op, ":") != 0)
                error_unexpected_token(tok, "expression pair");
            if (iterator->bin_op->left->type != VAR) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot iterate with non-variable '\x1b[31m%s\x1b[0m'\n", expr_to_str(iterator->bin_op->left, body));
                exit(1);
            }
            for_loop->iterator = iterator->bin_op->left->var;
            if (body->num_variables % 8 == 0)
                body->variables = realloc(body->variables, (body->num_variables + 8) * sizeof(struct Variable *));
            struct Variable *iter_var = malloc(sizeof(struct Variable));
            iter_var->is_private = true;
            iter_var->is_variadic = false;
            iter_var->name = strdup(for_loop->iterator->name);
            iter_var->value = malloc(sizeof(struct Expression));
            iter_var->value->type = VOID;
            body->variables[body->num_variables++] = iter_var;
            for_loop->iterable = iterator->bin_op->right;
            free(iterator->bin_op->left);
            free(iterator->bin_op->op);
            free(iterator->bin_op);
            free(iterator);
            if (tok->type != LINE)
                error_unexpected_token(tok, "newline");
            get_next_tok();
            for_loop->body = parse_body(indent + 1, body);
            cache_var(for_loop->body, for_loop->iterator);
            line->for_loop = for_loop;
            return line;
        }
        // Keyword placed improperly, e.g. lonely "else"
        error_unexpected_token(tok, "statement");
    }
    if (is_obj_def()) {
        // Object definition
        struct Object *obj = malloc(sizeof(struct Object));
        obj->is_private = 0;
        obj->num_args = 0;
        obj->params = NULL;
        obj->header = NULL;
        obj->body = calloc(1, sizeof(struct Body));
        obj->body->owner = body;
        obj->body->num_lines = 0;
        obj->body->lines = malloc(8 * sizeof(struct Line *));

        // Parse object name
        if (tok->type == OP) {
            obj->is_private = 1;
            get_next_tok();
            obj->name = strdup(tok->value);
            get_next_tok();
            if (tok->type != OP || tok->len != 1 || tok->value[0] != ')')
                error_unexpected_token(tok, "')'");
            get_next_tok();
        } else {
            obj->name = strdup(tok->value);
            get_next_tok();
        }
        // Parse parameters
        while (tok->type == ID || (tok->type == OP && tok->len == 1 && tok->value[0] == ',')) {
            // Eat comma if not first parameter
            if (obj->num_args > 0) {
                if (tok->type != OP || tok->len != 1 || tok->value[0] != ',')
                    error_unexpected_token(tok, "','");
                get_next_tok();
            }
            // Parse parameter name
            if (tok->type != ID)
                error_unexpected_token(tok, "parameter name");
            obj->params = realloc(obj->params, (obj->num_args + 1) * sizeof(struct Variable *));
            struct Variable *arg = malloc(sizeof(struct Variable));
            arg->name = strdup(tok->value);
            arg->value = NULL;
            arg->is_variadic = false;
            arg->is_private = false;
            if (obj->body->num_variables % 8 == 0)
                obj->body->variables = realloc(obj->body->variables, (obj->body->num_variables + 8) * sizeof(struct Variable *));
            obj->body->variables[obj->body->num_variables++] = arg;

            get_next_tok();

            // Parse .. for variadics (optional)
            if (tok->type == OP && tok->len == 2 && !strcmp(tok->value, "..")) {
                arg->is_variadic = 1;
                get_next_tok();
            }

            // Parse default value (optional)
            if (tok->type == OP && tok->value[0] == '=') {
                get_next_tok();
                struct Expression *arg_value = parse_expression(1100, obj->body, indent);
                struct Result value = eval_expr(arg_value, obj->body);
                if (!value.is_new) value.value = duplicate_expr(value.value);
                arg->value = value.value;
            } else {
                arg->value = malloc(sizeof(struct Expression));
                arg->value->type = VOID;
            }

            struct VariableAccess *param = malloc(sizeof(struct VariableAccess));
            param->name = arg->name;
            param->cache_idx = -1;
            cache_var(obj->body, param);
            obj->params[obj->num_args] = param;
            obj->num_args++;
        }

        // Parse header
        if (tok->type == OP && tok->len == 1 && tok->value[0] == '|') {
            get_next_tok();
            struct Line *header = parse_line(indent + 1, obj->body, 0);
            obj->header = header;
            for (int i = 0; i < obj->body->num_variables; i++) obj->body->variables[i]->is_private = false;
        }

        // Parse body
        if (tok->type == OP && tok->len == 1 && tok->value[0] == ';') {
            get_next_tok();
            maybe_consume_newline(1);
        } else {
            if (tok->type != LINE)
                error_unexpected_token(tok, "newline");
            get_next_tok();
            parse_into_body(indent + 1, obj->body);
        }

        body->objects = realloc(body->objects, (body->num_objects + 1) * sizeof(struct Object *));
        body->objects[body->num_objects] = obj;
        body->num_objects++;

        if (body->num_variables % 8 == 0)
            body->variables = realloc(body->variables, (body->num_variables + 8) * sizeof(struct Variable *));
        struct Variable *var = malloc(sizeof(struct Variable));
        var->is_private = false;
        var->name = strdup(obj->name);
        var->value = malloc(sizeof(struct Expression));
        var->value->type = OBJECT;
        var->value->object = duplicate_obj(obj);
        body->variables[body->num_variables] = var;
        body->num_variables++;

        return NULL;
    }
    // Expression
    struct Line *line = malloc(sizeof(struct Line));
    line->type = EXPRESSION;
    line->expression = parse_expression(0, body, indent);
    if (peek(-1)->type != LINE) maybe_consume_newline(consume_newline);
    return line;
}

int has_indent(int indent) {
    if (tok->type == END)
        return 0;
    for (int i = 0; i < indent; i++)
        if (peek(i)->type != IN)
            return 0;
    return 1;
}

// Assumes 8 lines allocated
void parse_into_body(int indent, struct Body *body) {
    int buf_size = 8;
    while (has_indent(indent)) {
        for (int i = 0; i < indent; i++)
            get_next_tok();
        if (body->num_lines >= buf_size) {
            buf_size *= 2;
            body->lines = realloc(body->lines, buf_size * sizeof(struct Line *));
        }
        struct Line *line = parse_line(indent, body, 1);
        if (line != NULL) {
            body->lines[body->num_lines] = line;
            body->num_lines++;
        }
    }
}

struct Body *parse_body(int indent, struct Body *owner) {
    struct Body *body = calloc(1, sizeof(struct Body));
    body->owner = owner;
    body->num_lines = 0;
    body->lines = malloc(8 * sizeof(struct Line *));
    parse_into_body(indent, body);
    return body;
}
