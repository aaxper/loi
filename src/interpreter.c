#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdbit.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "file_handler.h"
#include "interpreter.h"

struct Variable *find_var(struct Body *body, char *var) {
    for (int i = 0; i < body->num_variables; i++) if (!strcmp(var, body->variables[i]->name)) return body->variables[i];
    return body->owner == NULL ? NULL : find_var(body->owner, var);
}
struct Variable *cache_var(struct Body *body, struct VariableAccess *var) {
    for (uint32_t i = 0; i < body->cache_size; i++) if (!strcmp(var->name, body->cache_keys[i])) return body->cache_vals[var->cache_idx = i] = find_var(body, var->name);
    uint32_t cache_buf = stdc_bit_ceil(body->cache_size);
    if (!body->cache_size || body->cache_size == cache_buf) {
        body->cache_keys = realloc(body->cache_keys, (cache_buf *= 2) * sizeof(char *));
        body->cache_vals = realloc(body->cache_vals, cache_buf * sizeof(struct Variable *));
    }
    body->cache_keys[var->cache_idx = body->cache_size] = var->name;
    return body->cache_vals[body->cache_size++] = find_var(body, var->name);
}
struct Variable *get_var(struct Body *body, struct VariableAccess *var) {
    if (body->cache_vals[var->cache_idx] == NULL) body->cache_vals[var->cache_idx] = find_var(body, var->name);
    return body->cache_vals[var->cache_idx];
}

void resolve_includes(struct Body *body) {
    if (body->has_includes) return;
    body->has_includes = true;
    for (int i = 0; i < body->num_includes; i++) {
        struct Body *include = body_from_path(body->includes[i]);
        if (include == NULL) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Could not resolve file path '\x1b[31m%s\x1b[0m'\n", body->includes[i]);
            exit(1);
        }
        resolve_includes(include);
        for (int j = 0; j < include->num_objects; j++) {
            if (!include->objects[j]->is_private) {
                if (!body->num_objects || (uint32_t)body->num_objects == stdc_bit_ceil((uint32_t)body->num_objects))
                    body->objects = realloc(body->objects, stdc_bit_ceil((uint32_t)body->num_objects + 1) * sizeof(struct Variable *));
                body->objects[body->num_objects++] = duplicate_obj(include->objects[j]);
            }
        }
        for (int j = 0; j < include->num_variables; j++) {
            if (!body->num_variables || (uint32_t)body->num_variables == stdc_bit_ceil((uint32_t)body->num_variables))
                body->variables = realloc(body->variables, stdc_bit_ceil((uint32_t)body->num_variables + 1) * sizeof(struct Variable *));
            body->variables[body->num_variables] = malloc(sizeof(struct Variable));
            body->variables[body->num_variables]->is_private = false;
            body->variables[body->num_variables]->name = strdup(include->variables[j]->name);
            body->variables[body->num_variables]->value = duplicate_expr(include->variables[j]->value);
            body->num_variables++;
        }
    }
}

char *ftoa(double num) {
    char *str = malloc(25);
    snprintf(str, 25, "%.17g", num);
    return str;
}

char *expr_to_str(struct Expression *expr, struct Body *body) {
    struct Result evaled = eval_expr(expr, body);
    if (evaled.value->type == STR_LIT) {
        if (!evaled.is_new) return strdup(evaled.value->str_lit->value);
        char *str = evaled.value->str_lit->value;
        free(evaled.value->str_lit);
        free(evaled.value);
        return str;
    } else if (evaled.value->type == NUM_LIT) {
        char *str = ftoa(evaled.value->num_lit->value);
        if (evaled.is_new) free_expr(evaled.value);
        return str;
    } else if (evaled.value->type == VOID || evaled.value->type == EMPTY|| evaled.value->type == _CONTINUE || evaled.value->type == _BREAK || evaled.value->type == _RETURN) {
        if (evaled.is_new) free_expr(evaled.value);
        return strdup("void");
    } else if (evaled.value->type == BUILTIN) {
        if (!evaled.is_new) return strdup(evaled.value->var->name);
        char *str = evaled.value->var->name;
        free(evaled.value->var);
        free(evaled.value);
        return str;
    } else if (evaled.value->type == OBJECT) {
        // Check for .string() method
        for (int i = 0; i < evaled.value->object->body->num_objects; i++) {
            if (!strcmp(evaled.value->object->body->objects[i]->name, "string")) {
                struct Expression *result = execute_body(evaled.value->object->body->objects[i]->body);
                if (result->type != STR_LIT) {
                    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Stringify of '%s' (%s.string()) does not return string (returns \x1b[31m%s\x1b[0m)\n", evaled.value->object->name, evaled.value->object->name, expr_to_str(result, body));
                    exit(1);
                }
                char *str = result->str_lit->value;
                free(result->str_lit);
                free(result);
                if (evaled.is_new) free_expr(evaled.value);
                return str;
            }
        }

        // No .string() method; fallback
        int str_len = strlen(evaled.value->object->name);
        int buf_size = str_len + 3;
        char *str = malloc(buf_size);
        memcpy(str, evaled.value->object->name, str_len);
        str[str_len++] = '(';
        int has_arg = 0;
        for (int i = 0; i < evaled.value->object->body->num_variables; i++) {
            struct Variable *var = evaled.value->object->body->variables[i];
            if (var->is_private) continue;
            has_arg = 1;
            int is_str = var->value->type == STR_LIT;
            char *val_str = expr_to_str(var->value, evaled.value->object->body);
            int nl = strlen(var->name);
            int vl = strlen(val_str);
            int l = nl + 3 + vl;
            buf_size += l + 2;
            if (is_str) buf_size += 2;
            str = realloc(str, buf_size);
            memmove(str + str_len, var->name, nl);
            str_len += nl;
            str[str_len++] = ' ';
            str[str_len++] = '=';
            str[str_len++] = ' ';
            if (is_str) str[str_len++] = '"';
            memmove(str + str_len, val_str, vl);
            free(val_str);
            str_len += vl;
            if (is_str) str[str_len++] = '"';
            str[str_len++] = ',';
            str[str_len++] = ' ';
        }
        if (has_arg) str_len -= 2;
        str[str_len++] = ')';
        str[str_len] = 0;
        if (evaled.is_new) free_expr(evaled.value);
        return str;
    } else if (evaled.value->type == RAW_LIST || evaled.value->type == TUPLE || evaled.value->type == ARRAY) {
        struct RawList *raw_list;
        int len = 0;
        int buf = 8;
        char *str = malloc(buf * sizeof(char));
        if (evaled.value->type == RAW_LIST) {
            raw_list = evaled.value->raw_list;
        } else if (evaled.value->type == TUPLE) {
            raw_list = evaled.value->tuple->content;
            str[len++] = '(';
        } else if (evaled.value->type == ARRAY) {
            raw_list = evaled.value->array->content;
            str[len++] = '[';
        }
        str[len] = '\0';
        for (int i = 0; i < raw_list->len; i++) {
            if (i) {
                if (len + 2 >= buf) str = realloc(str, buf *= 2);
                str[len++] = ',';
                str[len++] = ' ';
                str[len] = '\0';
            }
            char *el = expr_to_str(raw_list->elements[i], body);
            int el_len = strlen(el);
            if (len + el_len >= buf) {
                while (len + el_len >= buf) buf *= 2;
                str = realloc(str, buf);
            }
            strcat(str, el);
            len += el_len;
            free(el);
        }
        if (evaled.value->type == TUPLE) {
            if (len + 1 >= buf) str = realloc(str, buf *= 2);
            str[len++] = ')';
        } else if (evaled.value->type == ARRAY) {
            if (len + 1 >= buf) str = realloc(str, buf *= 2);
            str[len++] = ']';
        }
        str[len] = '\0';
        if (evaled.is_new) free_expr(evaled.value);
        return str;
    }
    // Internal error: Unknown string - interpreter.c
    fprintf(stderr, "Error: Internal error UN-ST:INT:%d\n", expr->type);
    exit(1);
}

bool expr_to_bool(struct Expression *expr, struct Body *body) {
    struct Result evaled = eval_expr(expr, body);
    switch (evaled.value->type) {
    case NUM_LIT:
        double num = evaled.value->num_lit->value;
        if (evaled.is_new) free_expr(evaled.value);
        return num != 0;
    case STR_LIT:
        bool is_empty = *evaled.value->str_lit->value == '\0';
        if (evaled.is_new) free_expr(evaled.value);
        return !is_empty;
    default:
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Could not convert '\x1b[31m%s\x1b[0m' to boolean\n", expr_to_str(evaled.value, body));
        exit(1);
    }
}

struct LValue {
    union {
        struct Expression **value;
        struct Expression ***values;
    };
    uint64_t len;
};
struct LValue eval_lvalue(struct Expression *expr, struct Body *body, bool allow_lists) {
    if (expr->type == VAR) {
        struct Variable *var = get_var(body, expr->var);
        if (var == NULL) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Could not resolve name '\x1b[31m%s\x1b[0m'\n", expr->var->name);
            exit(1);
        }
        return (struct LValue){ .value = &var->value, .len = 1 };
    } else if (expr->type == MEMBER) {
        struct LValue lvalue = eval_lvalue(expr->member->object, body, false);
        char *member;
        if (expr->member->is_direct) member = expr->member->member->var->name;
        else member = expr_to_str(expr->member->member, body);
        if (lvalue.len == 1 && (*lvalue.value)->type == OBJECT) {
            for (int i = 0; i < (*lvalue.value)->object->body->num_variables; i++)
                if (!((*lvalue.value)->object->body->variables[i]->is_private || strcmp(member, (*lvalue.value)->object->body->variables[i]->name))) {
                    return (struct LValue) { .value = &(*lvalue.value)->object->body->variables[i]->value, .len = 1 };
                }
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot resolve member access '\x1b[31m%s\x1b[0m' in object %s (is it private...?)\n", member, expr_to_str(*lvalue.value, body));
            exit(1);
        }
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot access member '%s' of non-object '\x1b[31m%s\x1b[0m'\n", member, expr_to_str(*lvalue.value, body));
        exit(1);
    } else if (expr->type == INDEX) {
        struct LValue lvalue = eval_lvalue(expr->index->object, body, false);
        struct Result index = eval_expr(expr->index->index, body);
        struct RawList *list;
        if ((*lvalue.value)->type == RAW_LIST) list = (*lvalue.value)->raw_list;
        else if ((*lvalue.value)->type == TUPLE) list = (*lvalue.value)->tuple->content;
        else if ((*lvalue.value)->type == ARRAY) list = (*lvalue.value)->array->content;
        else {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot index into non-list '\x1b[31m%s\x1b[0m' (index: %s)\n", expr_to_str((*lvalue.value), body), expr_to_str(index.value, body));
            exit(1);
        }
        if (index.value->type != NUM_LIT) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot index into list %s with non-number '\x1b[31m%s\x1b[0m'\n", expr_to_str((*lvalue.value), body), expr_to_str(index.value, body));
            exit(1);
        }
        int64_t idx = index.value->num_lit->value;
        if (idx >= list->len || idx < 0) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Index '\x1b[31m%s\x1b[0m' into list %s exceeds bounds\n", expr_to_str(index.value, body), expr_to_str((*lvalue.value), body));
            exit(1);
        }
        return (struct LValue){ .value = &list->elements[idx], .len = 1 };
    } else if (allow_lists && expr->type == RAW_LIST) {
        struct LValue result = { .values = malloc(sizeof(struct Expression **) * expr->raw_list->len), .len = expr->raw_list->len };
        for (int i = 0; i < expr->raw_list->len; i++) {
            struct LValue lvalue = eval_lvalue(expr->raw_list->elements[i], body, false);
            result.values[i] = lvalue.value;
            free(lvalue.values);
        }
        return result;
    } else if (allow_lists && expr->type == TUPLE) {
        struct LValue result = { .values = malloc(sizeof(struct Expression **) * expr->tuple->content->len), .len = expr->tuple->content->len };
        for (int i = 0; i < expr->tuple->content->len; i++) {
            struct LValue lvalue = eval_lvalue(expr->tuple->content->elements[i], body, false);
            result.values[i] = lvalue.value;
        }
        return result;
    }
    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot assign to non-lvalue '\x1b[31m%s\x1b[0m'\n", expr_to_str(expr, body));
    exit(1);
}

#define DO_NUM_OP(val)                                              \
    if (left.is_new) {                                              \
        left.value->num_lit->value = val;                           \
        if (right.is_new) free_expr(right.value);                   \
        return left;                                                \
    } else if (right.is_new) {                                      \
        right.value->num_lit->value = val;                          \
        return right;                                               \
    } else {                                                        \
        struct Expression *new = malloc(sizeof(struct Expression)); \
        new->type = NUM_LIT;                                        \
        new->num_lit = malloc(sizeof(struct NumberLiteral));        \
        new->num_lit->value = val;                                  \
        return (struct Result){new, true};                          \
    }                                                               \
    (void)0
#define DO_NUM_BIN_OP(op) DO_NUM_OP(left.value->num_lit->value op right.value->num_lit->value)

#define DO_NUM_ASSIGN(val)                 \
    (*lvalue.value)->num_lit->value = val; \
    if (new.is_new) free_expr(new.value);  \
    return (struct Result){*lvalue.value, false};
#define DO_NUM_ASSIGN_OP(op)                                          \
    (*lvalue.value)->num_lit->value op## = new.value->num_lit->value; \
    if (new.is_new) free_expr(new.value);                             \
    return (struct Result){*lvalue.value, false};

struct Expression *eval_call(struct Expression *callee, struct RawList *args, bool is_virtual, struct Body *body) {
    if (callee->type == VAR) {
        if (!strcmp(callee->var->name, "println") || !strcmp(callee->var->name, "print")) {
            int file_loc = -1;
            for (int i = 0; i < args->len; i++) {
                if (args->elements[i]->type == BIN_OP && !strcmp(args->elements[i]->bin_op->op, ":") && args->elements[i]->bin_op->left->type == VAR && !strcmp(args->elements[i]->bin_op->left->var->name, "file")) {
                    file_loc = i;
                    break;
                }
            }

            FILE *file;
            if (file_loc == -1) file = stdout;
            else {
                char *f_str = expr_to_str(args->elements[file_loc]->bin_op->right, body);
                file = fopen(f_str, "w");
                free(f_str);
            }

            for (int i = 0; i < args->len; i++) {
                if (i == file_loc) continue;
                char *str = expr_to_str(args->elements[i], body);
                fputs(str, file);
                free(str);
            }
            if (!strcmp(callee->var->name, "println")) fputs("\n", file);

            fflush(file);

            if (file_loc != -1) fclose(file);

            struct Expression *new_expr = malloc(sizeof(struct Expression));
            new_expr->type = VOID;
            return new_expr;
        } else if (!strcmp(callee->var->name, "readln")) {
            if (args->len > 0) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Too many arguments to function 'readln'\n");
                exit(1);
            }

            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = STR_LIT;
            result->str_lit = malloc(sizeof(struct StringLiteral));
            result->str_lit->value = NULL;
            size_t len = 0;
            len = getline(&result->str_lit->value, &len, stdin);
            result->str_lit->value[len - 1] = '\0';
            result->str_lit->value = realloc(result->str_lit->value, stdc_bit_ceil(len));
            return result;
        } else if (!strcmp(callee->var->name, "read")) {
            if (args->len != 1) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'read' takes exactly one argument\n");
                exit(1);
            }

            char *f_str = expr_to_str(args->elements[0], body);
            FILE *file = fopen(f_str, "r");

            if (fseek(file, 0, SEEK_END) != 0) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Failed to read file '\x1b[31m%s\x1b[0m'\n", f_str);
                exit(1);
            }

            int64_t len = ftell(file);
            if (len < 0) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Failed to read file '\x1b[31m%s\x1b[0m'\n", f_str);
                exit(1);
            }
            rewind(file);

            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = STR_LIT;
            result->str_lit = malloc(sizeof(struct StringLiteral));
            result->str_lit->value = malloc(stdc_bit_ceil((uint64_t)len + 1));

            if (fread(result->str_lit->value, 1, len, file) != (uint64_t)len) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Failed to read file '\x1b[31m%s\x1b[0m'\n", f_str);
                exit(1);
            }
            free(f_str);
            fclose(file);
            result->str_lit->value[len] = '\0';

            return result;
        } else if (!strcmp(callee->var->name, "exec")) {
            if (args->len != 1) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'exec' takes exactly one argument\n");
                exit(1);
            }
            struct Result arg = eval_expr(args->elements[0], body);
            char *cmd = expr_to_str(arg.value, body);
            int ret = system(cmd);
            free(cmd);
            if (arg.is_new) free_expr(arg.value);

            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = NUM_LIT;
            result->num_lit = malloc(sizeof(struct NumberLiteral));
            result->num_lit->value = ret;
            return result;
        } else if (!strcmp(callee->var->name, "getenv")) {
            if (args->len != 1) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'getenv' takes exactly one argument\n");
                exit(1);
            }
            struct Result arg = eval_expr(args->elements[0], body);
            char *var = expr_to_str(arg.value, body);
            char *val = getenv(var);
            free(var);
            if (arg.is_new) free_expr(arg.value);

            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = STR_LIT;
            result->str_lit = malloc(sizeof(struct StringLiteral));
            uint64_t len = strlen(val) + 1;
            result->str_lit->value = malloc(stdc_bit_ceil(len));
            memcpy(result->str_lit->value, val, len);
            return result;
        } else if (!strcmp(callee->var->name, "is_list")) {
            if (args->len != 1) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'is_list' takes exactly one argument\n");
                exit(1);
            }

            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = NUM_LIT;
            result->num_lit = malloc(sizeof(struct NumberLiteral));
            struct Result arg = eval_expr(args->elements[0], body);
            result->num_lit->value = arg.value->type == ARRAY || arg.value->type == TUPLE || arg.value->type == RAW_LIST;
            if (arg.is_new) free_expr(arg.value);

            return result;
        }
    }
    struct Result callee_res = eval_expr(callee, body);
    if (callee_res.value->type == NUM_LIT) {
        if (args->len != 1) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'num' takes exactly one argument\n");
            exit(1);
        }
        struct Result arg = eval_expr(args->elements[0], body);
        if (!arg.is_new) arg.value = duplicate_expr(arg.value);
        if (arg.value->type == NUM_LIT) return arg.value;
        if (arg.value->type == STR_LIT) {
            struct Expression *result = malloc(sizeof(struct Expression));
            result->type = NUM_LIT;
            result->num_lit = malloc(sizeof(struct NumberLiteral));
            result->num_lit->value = atof(arg.value->str_lit->value);
            if (arg.is_new) free_expr(arg.value);
            return result;
        }
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Value '\x1b[31m%s\x1b[0m] cannot be converted to number'\n", expr_to_str(arg.value, body));
        exit(1);
    } else if (callee_res.value->type == STR_LIT) {
        if (args->len != 1) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Function 'string' takes exactly one argument\n");
            exit(1);
        }
        struct Expression *result = malloc(sizeof(struct Expression));
        result->type = STR_LIT;
        result->str_lit = malloc(sizeof(struct NumberLiteral));
        result->str_lit->value = expr_to_str(args->elements[0], body);
        return result;
    } else if (callee_res.value->type == STR_LIT) {
    }
    struct Expression *callee_obj = callee_res.value;
    if (!callee_res.is_new) callee_obj = duplicate_expr(callee_obj);
    if (callee_obj->type != OBJECT) {
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Call of expression '%s' could not be resolved because it is not a function", expr_to_str(callee_obj, body));
        if (args->len > 0) {
            fprintf(stderr, " (inputs: \x1b[31m");
            for (int i = 0; i < args->len; i++) {
                if (i) fprintf(stderr, "\x1b[0m, \x1b[31m");
                fprintf(stderr, "%s", expr_to_str(args->elements[i], body));
            }
            fprintf(stderr, "\x1b[0m)");
        }
        fprintf(stderr, "\n");
        exit(1);
    }

    int positionals = 0;
    for (int i = 0; i < args->len; i++) {
        struct Expression *arg =args->elements[i];
        if (arg->type == BIN_OP && arg->bin_op->op[0] == ':') {
            if (arg->bin_op->left->type != VAR) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot assign to non-variable '\x1b[31m%s\x1b[0m' (value: \x1b[31m%s\x1b[0m)\n", expr_to_str(arg->bin_op->left, body), expr_to_str(arg->bin_op->right, body));
                exit(1);
            }
            cache_var(callee_obj->object->body, arg->bin_op->left->var);
            struct Variable *var = get_var(callee_obj->object->body, arg->bin_op->left->var);
            free_expr(var->value);
            struct Result evaled = eval_expr(arg->bin_op->right, body);
            var->value = evaled.value;
            if (!evaled.is_new) var->value = duplicate_expr(var->value);
        } else {
            if (positionals == callee_obj->object->num_args) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Too many arguments to function '%s' (", expr_to_str(callee_obj, body));
                for (int j = 0; j < args->len; j++) {
                    if (j) fprintf(stderr, ", ");
                    if (j >= positionals) fprintf(stderr, "\x1b[31m");
                    fprintf(stderr, "%s\x1b[0m", expr_to_str(args->elements[j], body));
                }
                fprintf(stderr, ")\n");
                exit(1);
            }
            struct Variable *var = get_var(callee_obj->object->body, callee_obj->object->params[positionals++]);
            free_expr(var->value);
            struct Result evaled = eval_expr(arg, body);
            var->value = evaled.value;
            if (!evaled.is_new) var->value = duplicate_expr(var->value);
        }
    }
    if (!is_virtual) {
        if (callee_obj->object->header != NULL) {
            if (callee_obj->object->header->type != EXPRESSION) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Object '%s' has non-expression header line\n", expr_to_str(callee_obj, body));
                exit(1);
            }
            struct Result res = eval_expr(callee_obj->object->header->expression, callee_obj->object->body);
            if (res.is_new) free_expr(res.value);
        }
        struct Expression *result = execute_body(callee_obj->object->body);
        if (result->type != _RETURN && result->type != EMPTY) {
            if (result->type != OBJECT && result->type != RAW_LIST && result->type != TUPLE && result->type != ARRAY) {
                free_expr(callee_obj);
            } else {
                free(callee_obj->object->body->cache_vals);
                free(callee_obj->object->body->objects);
                free(callee_obj->object);
                free(callee_obj);
            }
            return result;
        }
        free_expr(result);
    }
    return callee_obj;
}

struct Result eval_expr(struct Expression *expr, struct Body *body) {
    if (expr->type == NUM_LIT || expr->type == STR_LIT || expr->type == OBJECT || expr->type == VOID || expr->type == EMPTY || expr->type == BUILTIN || expr->type == _BREAK || expr->type == _CONTINUE || expr->type == _RETURN) {
        return (struct Result){ expr, false };
    } else if (expr->type == TUPLE) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = TUPLE;
        dup->tuple = malloc(sizeof(struct Tuple));
        dup->tuple->content = malloc(sizeof(struct RawList));
        dup->tuple->content->len = expr->tuple->content->len;
        dup->tuple->content->elements = malloc(stdc_bit_ceil((uint32_t) expr->tuple->content->len) * sizeof(struct Expression *));
        for (int i = 0; i < expr->tuple->content->len; i++) {
            struct Result evaled = eval_expr(expr->tuple->content->elements[i], body);
            if (evaled.is_new) dup->tuple->content->elements[i] = evaled.value;
            else dup->tuple->content->elements[i] = duplicate_expr(evaled.value);
        }
        return (struct Result){ dup, true };
    } else if (expr->type == ARRAY) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = ARRAY;
        dup->array = malloc(sizeof(struct Array));
        dup->array->content = malloc(sizeof(struct RawList));
        dup->array->content->len = expr->array->content->len;
        dup->array->content->elements = malloc(stdc_bit_ceil((uint32_t) expr->array->content->len) * sizeof(struct Expression *));
        for (int i = 0; i < expr->array->content->len; i++) {
            struct Result evaled = eval_expr(expr->array->content->elements[i], body);
            if (evaled.is_new) dup->array->content->elements[i] = evaled.value;
            else dup->array->content->elements[i] = duplicate_expr(evaled.value);
        }
        return (struct Result){ dup, true };
    } else if (expr->type == RAW_LIST) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = RAW_LIST;
        dup->raw_list = malloc(sizeof(struct RawList));
        dup->raw_list->len = expr->raw_list->len;
        dup->raw_list->elements = malloc(dup->raw_list->len * sizeof(struct Expression *));
        for (int i = 0; i < expr->raw_list->len; i++) {
            struct Result evaled = eval_expr(expr->raw_list->elements[i], body);
            if (evaled.is_new) dup->raw_list->elements[i] = evaled.value;
            else dup->raw_list->elements[i] = duplicate_expr(evaled.value);
        }
        return (struct Result){ dup, true };
    } else if (expr->type == BIN_OP) {
        char *op = expr->bin_op->op;

        if (!strcmp(expr->bin_op->op, "or")) {
            if (expr_to_bool(expr->bin_op->left, body)) {
                struct Expression *new = malloc(sizeof(struct Expression));
                new->type = NUM_LIT;
                new->num_lit = malloc(sizeof(struct NumberLiteral));
                new->num_lit->value = 1;
                return (struct Result){ new, true };
            }
            struct Expression *new = malloc(sizeof(struct Expression));
            new->type = NUM_LIT;
            new->num_lit = malloc(sizeof(struct NumberLiteral));
            new->num_lit->value = expr_to_bool(expr->bin_op->right, body);
            return (struct Result){ new, true };
        }
        if (!strcmp(expr->bin_op->op, "and")) {
            if (!expr_to_bool(expr->bin_op->left, body)) {
                struct Expression *new = malloc(sizeof(struct Expression));
                new->type = NUM_LIT;
                new->num_lit = malloc(sizeof(struct NumberLiteral));
                new->num_lit->value = 0;
                return (struct Result){ new, true };
            }
            struct Expression *new = malloc(sizeof(struct Expression));
            new->type = NUM_LIT;
            new->num_lit = malloc(sizeof(struct NumberLiteral));
            new->num_lit->value = expr_to_bool(expr->bin_op->right, body);
            return (struct Result){ new, true };
        }

        struct Result left  = eval_expr(expr->bin_op->left, body);
        struct Result right = eval_expr(expr->bin_op->right, body);
        if (strlen(op) == 1 && op[0] == '+') {
            if (left.value->type == STR_LIT || right.value->type == STR_LIT) {
                if (left.is_new && left.value->type == STR_LIT) {
                    char *r_str = expr_to_str(right.value, body);
                    int l_len = strlen(left.value->str_lit->value);
                    int r_len = strlen(r_str);
                    uint32_t len = l_len + r_len;

                    if (len >= stdc_bit_ceil((uint32_t)l_len))
                        left.value->str_lit->value = realloc(left.value->str_lit->value, stdc_bit_ceil(len + 1) * sizeof(char));
                    strcat(left.value->str_lit->value, r_str);
                    left.value->str_lit->value[len] = '\0';

                    free(r_str);
                    if (right.is_new) free_expr(right.value);

                    return left;
                } else if (right.is_new && right.value->type == STR_LIT) {
                    char *l_str = expr_to_str(left.value, body);
                    int l_len = strlen(l_str);
                    int r_len = strlen(right.value->str_lit->value);
                    uint32_t len = l_len + r_len;

                    if (len >= stdc_bit_ceil((uint32_t)r_len))
                        right.value->str_lit->value = realloc(right.value->str_lit->value, stdc_bit_ceil(len + 1) * sizeof(char));
                    memmove(right.value->str_lit->value + l_len, right.value->str_lit->value, r_len);
                    memcpy(right.value->str_lit->value, l_str, l_len);
                    right.value->str_lit->value[len] = '\0';

                    free(l_str);
                    if (left.is_new) free_expr(left.value);

                    return right;
                }  else {
                    char *l_str = expr_to_str(left.value, body);
                    char *r_str = expr_to_str(right.value, body);
                    int l_len = strlen(l_str);
                    int r_len = strlen(r_str);
                    uint32_t len = l_len + r_len;

                    struct Expression *new = malloc(sizeof(struct Expression));
                    new->type = STR_LIT;
                    new->str_lit= malloc(sizeof(struct StringLiteral));
                    new->str_lit->value = malloc(stdc_bit_ceil(len + 1) * sizeof(char));

                    memcpy(new->str_lit->value, l_str, l_len);
                    memcpy(new->str_lit->value + l_len, r_str, r_len);
                    new->str_lit->value[len] = '\0';

                    free(l_str);
                    free(r_str);
                    if (left.is_new) free_expr(left.value);
                    if (right.is_new) free_expr(right.value);

                    return (struct Result){ new, true };
                }
            } else if (left.value->type == ARRAY && right.value->type == ARRAY) {
                int len = left.value->array->content->len + right.value->array->content->len;
                if (left.is_new) {
                    if ((uint32_t)len > stdc_bit_ceil((uint32_t)left.value->array->content->len))
                        left.value->array->content->elements = realloc(left.value->array->content->elements, len * sizeof(struct Expression *));
                    for (int i = 0; i < right.value->array->content->len; i++)
                        left.value->array->content->elements[left.value->array->content->len + i] = duplicate_expr(right.value->array->content->elements[i]);

                    left.value->array->content->len = len;

                    if (right.is_new) {
                        free(right.value->array->content->elements);
                        free(right.value->array->content);
                        free(right.value->array);
                        free(right.value);
                    }

                    return left;
                } else if (right.is_new) {
                    if ((uint32_t)len > stdc_bit_ceil((uint32_t)right.value->array->content->len))
                        right.value->array->content->elements = realloc(right.value->array->content->elements, len * sizeof(struct Expression *));

                    memmove(right.value->array->content->elements + left.value->array->content->len, right.value->array->content->elements, right.value->array->content->len * sizeof(struct Expression *));
                    for (int i = 0; i < left.value->array->content->len; i++)
                        right.value->array->content->elements[i] = duplicate_expr(left.value->array->content->elements[i]);

                    right.value->array->content->len = len;

                    return right;
                } else {
                    struct Expression *new = malloc(sizeof(struct Expression));
                    new->type = ARRAY;
                    new->array = malloc(sizeof(struct Array));
                    new->array->content = malloc(sizeof(struct RawList));
                    new->array->content->elements = malloc(stdc_bit_ceil((uint32_t)len) * sizeof(struct Expression *));
                    for (int i = 0; i < left.value->array->content->len; i++)
                        new->array->content->elements[i] = duplicate_expr(left.value->array->content->elements[i]);
                    for (int i = 0; i < right.value->array->content->len; i++)
                        new->array->content->elements[left.value->array->content->len + i] = duplicate_expr(right.value->array->content->elements[i]);
                    new->array->content->len = len;
                    return (struct Result){ new, true };
                }
            }
        } else if (strlen(op) == 2 && op[0] == '=' && op[1] == '=') {
            if (left.value->type != right.value->type) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = 0;
                if (left.is_new) free_expr(left.value);
                if (right.is_new) free_expr(right.value);
                return (struct Result){ result, true };
            }
            if (left.value->type == STR_LIT) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = !strcmp(left.value->str_lit->value, right.value->str_lit->value);
                if (left.is_new) free_expr(left.value);
                if (right.is_new) free_expr(right.value);
                return (struct Result){ result, true };
            }
        } else if (strlen(op) == 2 && op[0] == '!' && op[1] == '=') {
            if (left.value->type != right.value->type) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = 1;
                if (left.is_new) free_expr(left.value);
                if (right.is_new) free_expr(right.value);
                return (struct Result){ result, true };
            }
            if (left.value->type == STR_LIT) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = !!strcmp(left.value->str_lit->value, right.value->str_lit->value);
                if (left.is_new) free_expr(left.value);
                if (right.is_new) free_expr(right.value);
                return (struct Result){ result, true };
            }
        }
        if (left.value->type == NUM_LIT && right.value->type == NUM_LIT) {
            if (strlen(op) == 1) switch (op[0]) {
                case '+': DO_NUM_BIN_OP(+);
                case '-': DO_NUM_BIN_OP(-);
                case '*': DO_NUM_BIN_OP(*);
                case '/': DO_NUM_BIN_OP(/);
                case '<': DO_NUM_BIN_OP(<);
                case '>': DO_NUM_BIN_OP(>);
                case '%': DO_NUM_OP((int64_t) left.value->num_lit->value % (int64_t)right.value->num_lit->value);
                case '&': DO_NUM_OP((int64_t) left.value->num_lit->value & (int64_t)right.value->num_lit->value);
                case '|': DO_NUM_OP((int64_t) left.value->num_lit->value | (int64_t)right.value->num_lit->value);
                case '~': DO_NUM_OP((int64_t) left.value->num_lit->value ^ (int64_t)right.value->num_lit->value);
                case '^': DO_NUM_OP(pow(left.value->num_lit->value, right.value->num_lit->value));
            } else if (!strcmp(op, "==")) { DO_NUM_BIN_OP(==);
            } else if (!strcmp(op, "!=")) { DO_NUM_BIN_OP(!=);
            } else if (!strcmp(op, "<=")) { DO_NUM_BIN_OP(<=);
            } else if (!strcmp(op, ">=")) { DO_NUM_BIN_OP(>=);
            } else if (!strcmp(op, "<<")) { DO_NUM_OP((int64_t) left.value->num_lit->value << (int64_t)right.value->num_lit->value);
            } else if (!strcmp(op, ">>")) { DO_NUM_OP((int64_t) left.value->num_lit->value >> (int64_t)right.value->num_lit->value);
            } else if (!strcmp(op, "..")) {
                int64_t l = left.value->num_lit->value;
                int64_t r = right.value->num_lit->value;
                struct Expression *new = malloc(sizeof(struct Expression));
                new->type = ARRAY;
                new->array = malloc(sizeof(struct Array));
                new->array->content = malloc(sizeof(struct RawList));
                int64_t len = (r > l ? r - l : l - r) + 1;
                new->array->content->len = len;
                new->array->content->elements = malloc(stdc_bit_ceil((uint64_t)new->array->content->len) * sizeof(struct Variable *));
                if (r > l) for (int64_t i = 0; i < len; i++) {
                    new->array->content->elements[i] = malloc(sizeof(struct Expression));
                    new->array->content->elements[i]->type = NUM_LIT;
                    new->array->content->elements[i]->num_lit = malloc(sizeof(struct NumberLiteral));
                    new->array->content->elements[i]->num_lit->value = l + i;
                } else for (int64_t i = 0; i < len; i++) {
                    new->array->content->elements[i] = malloc(sizeof(struct Expression));
                    new->array->content->elements[i]->type = NUM_LIT;
                    new->array->content->elements[i]->num_lit = malloc(sizeof(struct NumberLiteral));
                    new->array->content->elements[i]->num_lit->value = l - i;
                }
                if (left.is_new) free_expr(left.value);
                if (right.is_new) free_expr(right.value);
                return (struct Result){ new, true };
            }
        }
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Operator '%s' not supported for these types: \x1b[31m%s\x1b[0m, \x1b[31m%s\x1b[0m\n", op, expr_to_str(left.value, body), expr_to_str(right.value, body));
        exit(1);
    } else if (expr->type == CALL || expr->type == VIRTUAL_CALL) {
        return (struct Result){ eval_call(expr->call->callee, expr->call->args, expr->type == VIRTUAL_CALL, body), true };
    } else if (expr->type == VAR) {
        struct Variable *var = get_var(body, expr->var);
        if (var == NULL) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Could not resolve name '\x1b[31m%s\x1b[0m'\n", expr->var->name);
            exit(1);
        }
        return (struct Result){ var->value, false };
    } else if (expr->type == ASSIGNMENT) {
        struct LValue lvalue = eval_lvalue(expr->assignment->target, body, true);
        struct Result new = eval_expr(expr->assignment->value, body);
        if (lvalue.len == 1) {
            if (strlen(expr->assignment->op) == 1) {
            if (!new.is_new) new.value = duplicate_expr(new.value);
                free_expr(*lvalue.value);
                *lvalue.value = new.value;
                return (struct Result){ new.value, false };
            } else {
                if (expr->assignment->op[0] == '+') {
                    if ((*lvalue.value)->type == STR_LIT) {
                        char *r_str = expr_to_str(new.value, body);
                        int l_len = strlen((*lvalue.value)->str_lit->value);
                        int r_len = strlen(r_str);
                        uint32_t len = l_len + r_len;

                        if (len >= stdc_bit_ceil((uint32_t)l_len))
                            (*lvalue.value)->str_lit->value = realloc((*lvalue.value)->str_lit->value, stdc_bit_ceil(len + 1) * sizeof(char));

                        strcat((*lvalue.value)->str_lit->value, r_str);
                        (*lvalue.value)->str_lit->value[len] = '\0';

                        free(r_str);
                        if (new.is_new) free_expr(new.value);

                        return (struct Result){ *lvalue.value, false };
                    } else if ((*lvalue.value)->type == ARRAY && new.value->type == ARRAY) {
                        int len = (*lvalue.value)->array->content->len + new.value->array->content->len;

                        if ((uint32_t)len > stdc_bit_ceil((uint32_t)(*lvalue.value)->array->content->len))
                            (*lvalue.value)->array->content->elements = realloc((*lvalue.value)->array->content->elements, stdc_bit_ceil((uint64_t)len) * sizeof(struct Expression *));
                        for (int i = 0; i < new.value->array->content->len; i++)
                            (*lvalue.value)->array->content->elements[(*lvalue.value)->array->content->len + i] = duplicate_expr(new.value->array->content->elements[i]);

                        (*lvalue.value)->array->content->len = len;
                        if (new.is_new) free_expr(new.value);

                        return (struct Result){ *lvalue.value, false };
                    }
                }
                if ((*lvalue.value)->type == NUM_LIT && new.value->type == NUM_LIT) switch (expr->assignment->op[0]) {
                    case '+': DO_NUM_ASSIGN_OP(+);
                    case '-': DO_NUM_ASSIGN_OP(-);
                    case '*': DO_NUM_ASSIGN_OP(*);
                    case '/': DO_NUM_ASSIGN_OP(/);
                    case '%': DO_NUM_ASSIGN((int64_t)(*lvalue.value)->num_lit->value % (uint64_t)new.value->num_lit->value;);
                    case '^': DO_NUM_ASSIGN(pow((*lvalue.value)->num_lit->value, (uint64_t)new.value->num_lit->value));
                }

                // Fall back to regular operator
                struct Expression *tmp = malloc(sizeof(struct Expression));
                tmp->type = BIN_OP;
                tmp->bin_op = malloc(sizeof(struct BinaryOperation));
                tmp->bin_op->op = malloc(2);
                tmp->bin_op->op[0] = expr->assignment->op[0];
                tmp->bin_op->op[1] = '\0';
                tmp->bin_op->left = *lvalue.value;
                tmp->bin_op->right = new.value;

                struct Result evaled = eval_expr(tmp, body);
                if (!evaled.is_new) evaled.value = duplicate_expr(evaled.value);
                free_expr(*lvalue.value);
                *lvalue.value = evaled.value;
                return (struct Result){ new.value, false };
            }
        } else {
            if (!new.is_new) new.value = duplicate_expr(new.value);
            if (strlen(expr->assignment->op) != 1) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot use '\x1b[31m%s\x1b[0m' operator assignment on multiple lvalue (value: '%s)'\n", expr->assignment->op, expr_to_str(new.value, body));
                exit(1);
            }
            if (new.value->type == RAW_LIST || new.value->type == TUPLE || new.value->type == ARRAY) {
                struct RawList *list;
                if (new.value->type == RAW_LIST) list = new.value->raw_list;
                else if (new.value->type == TUPLE) list = new.value->tuple->content;
                else if (new.value->type == ARRAY) list = new.value->array->content;
                if ((uint64_t) list->len != lvalue.len) {
                    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Length mismatch between '\x1b[31m%s\x1b[0m' and lvalue of length \x1b[31m%lu\x1b[0m\n", expr_to_str(new.value, body), lvalue.len);
                    exit(1);
                }
                for (int i = 0; i < list->len; i++) {
                    free_expr(*lvalue.values[i]);
                    *lvalue.values[i] = duplicate_expr(list->elements[i]);
                }
                free(lvalue.values);
                return (struct Result){new.value, true};
            } else {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot assign single value '\x1b[31m%s\x1b[0m' to multiple lvalue\n", expr_to_str(new.value, body));
                exit(1);
            }
        }
    } else if (expr->type == MEMBER) {
        struct Result evaled = eval_expr(expr->member->object, body);
        char *member;
        if (expr->member->is_direct) member = expr->member->member->var->name;
        else member = expr_to_str(expr->member->member, body);
        if (evaled.value->type == OBJECT) {
            resolve_includes(evaled.value->object->body);
            for (int i = 0; i < evaled.value->object->body->num_variables; i++)
                if (!(evaled.value->object->body->variables[i]->is_private || strcmp(member, evaled.value->object->body->variables[i]->name))) {
                    return (struct Result){ evaled.value->object->body->variables[i]->value, false };
                }
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot resolve member access '\x1b[31m%s\x1b[0m' in object %s (is it private...?)\n", member, expr_to_str(evaled.value, body));
            exit(1);
        } else if (evaled.value->type == RAW_LIST || evaled.value->type == TUPLE || evaled.value->type == ARRAY) {
            if (!strcmp(member, "len")) {
                struct RawList *list;
                if (evaled.value->type == RAW_LIST) list = evaled.value->raw_list;
                else if (evaled.value->type == TUPLE) list = evaled.value->tuple->content;
                else if (evaled.value->type == ARRAY) list = evaled.value->array->content;
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = list->len;
                if (evaled.is_new) free_expr(evaled.value);
                return (struct Result){result, true};
            }
        } else if (evaled.value->type == STR_LIT) {
            if (!strcmp(member, "len")) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                result->num_lit->value = strlen(evaled.value->str_lit->value);
                if (evaled.is_new) free_expr(evaled.value);
                return (struct Result){result, true};
            } else if (!strcmp(member, "ascii")) {
                struct Expression *result = malloc(sizeof(struct Expression));
                result->type = NUM_LIT;
                result->num_lit = malloc(sizeof(struct NumberLiteral));
                if (strlen(evaled.value->str_lit->value) != 1) {
                    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m String input to .ascii must have length 1\n");
                    exit(1);
                }
                result->num_lit->value = evaled.value->str_lit->value[0];
                if (evaled.is_new) free_expr(evaled.value);
                return (struct Result){result, true};
            }
        }
        fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot access member '%s' of non-object '\x1b[31m%s\x1b[0m'\n", member, expr_to_str(evaled.value, body));
        exit(1);
    } else if (expr->type == INDEX) {
        struct Result object = eval_expr(expr->index->object, body);
        struct Result index = eval_expr(expr->index->index, body);
        struct RawList *list;
        if (object.value->type == RAW_LIST) list = object.value->raw_list;
        else if (object.value->type == TUPLE) list = object.value->tuple->content;
        else if (object.value->type == ARRAY) list = object.value->array->content;
        else if (object.value->type == STR_LIT) {
            if (index.value->type != NUM_LIT) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot index into string \"%s\" with non-number '\x1b[31m%s\x1b[0m'\n", expr_to_str(object.value, body), expr_to_str(index.value, body));
                exit(1);
            }
            int64_t idx = index.value->num_lit->value;
            if (idx >= (int64_t) strlen(object.value->str_lit->value) || idx < 0) {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Index '\x1b[31m%s\x1b[0m' into string \"%s\" exceeds bounds\n", expr_to_str(index.value, body), expr_to_str(object.value, body));
                exit(1);
            }
            char c = object.value->str_lit->value[idx];
            if (object.is_new) {
                if (index.is_new) free_expr(index.value);
                object.value->str_lit->value[0] = c;
                object.value->str_lit->value[1] = '\0';
                return object;
            }
            if (index.is_new) {
                free(index.value->num_lit);
                index.value->type = STR_LIT;
                index.value->str_lit = malloc(sizeof(struct StringLiteral));
                index.value->str_lit->value = malloc(2);
                index.value->str_lit->value[0] = c;
                index.value->str_lit->value[1] = '\0';
                return index;
            }
            struct Expression *new = malloc(sizeof(struct Expression));
            new->type = STR_LIT;
            new->str_lit = malloc(sizeof(struct StringLiteral));
            new->str_lit->value = malloc(2);
            new->str_lit->value[0] = c;
            new->str_lit->value[1] = '\0';
            return (struct Result){ new, true };
        }
        else {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot index into non-list '\x1b[31m%s\x1b[0m' (index: %s)\n", expr_to_str(object.value, body), expr_to_str(index.value, body));
            exit(1);
        }
        if (index.value->type != NUM_LIT) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot index into list %s with non-number '\x1b[31m%s\x1b[0m'\n", expr_to_str(object.value, body), expr_to_str(index.value, body));
            exit(1);
        }
        int64_t idx = index.value->num_lit->value;
        if (idx >= list->len || idx < 0) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Index '\x1b[31m%s\x1b[0m' into list %s exceeds bounds\n", expr_to_str(index.value, body), expr_to_str(object.value, body));
            exit(1);
        }
        struct Expression *val = list->elements[idx];
        if (index.is_new) free_expr(index.value);
        if (object.is_new) {
            for (int64_t i = 0; i < list->len; i++) if (i != idx) free_expr(list->elements[i]);
            free(list->elements);
            if (object.value->type == TUPLE) {
                free(object.value->tuple);
                free(object.value);
            } else if (object.value->type == ARRAY) {
                free(object.value->array);
                free(object.value);
            }
            free(list);
            return (struct Result){ val, true };
        } else return (struct Result){ val, false };
    } else if (expr->type == QUERY) {
        struct Result evaled = eval_expr(expr->member->object, body);
        if (evaled.value->type != OBJECT) {
            fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot query non-object '\x1b[31m%s\x1b[0m'\n", expr_to_str(evaled.value, body));
            exit(1);
        }
        struct Expression *result = malloc(sizeof(struct Expression));
        result->type = ARRAY;
        result->array = malloc(sizeof(struct Array));
        result->array->content = malloc(sizeof(struct RawList));
        if (expr->query->all) {
            uint32_t num = evaled.value->object->body->num_variables;
            uint32_t real_num = 0;
            result->array->content->elements = malloc(stdc_bit_ceil(num) * sizeof(struct Expression));
            for (uint32_t i = 0; i < num; i++) {
                for (; i < num && evaled.value->object->body->variables[i]->is_private; i++);
                if (i == num) break;
                result->array->content->elements[real_num] = malloc(sizeof(struct Expression));
                result->array->content->elements[real_num]->type = STR_LIT;
                result->array->content->elements[real_num]->str_lit = malloc(sizeof(struct StringLiteral));
                uint32_t len = strlen(evaled.value->object->body->variables[i]->name);
                result->array->content->elements[real_num]->str_lit->value = malloc(stdc_bit_ceil(len + 1) * sizeof(char));
                memcpy(result->array->content->elements[real_num]->str_lit->value, evaled.value->object->body->variables[i]->name, len + 1);
                real_num++;
            }
            result->array->content->len = real_num;
            if (evaled.is_new) free_expr(evaled.value);
            return (struct Result){ result, true };
        } else {
            uint32_t num = evaled.value->object->num_args;
            result->array->content->elements = malloc(stdc_bit_ceil(num) * sizeof(struct Expression));
            for (uint32_t i = 0; i < num; i++) {
                result->array->content->elements[i] = malloc(sizeof(struct Expression));
                result->array->content->elements[i]->type = STR_LIT;
                result->array->content->elements[i]->str_lit = malloc(sizeof(struct StringLiteral));
                uint32_t len = strlen(evaled.value->object->params[i]->name);
                result->array->content->elements[i]->str_lit->value = malloc(stdc_bit_ceil(len + 1) * sizeof(char));
                memcpy(result->array->content->elements[i]->str_lit->value, evaled.value->object->params[i]->name, len + 1);
            }
            result->array->content->len = num;
            if (evaled.is_new) free_expr(evaled.value);
            return (struct Result){ result, true };
        }
    }
    // Internal error: Unknown expression - interpreter.c
    fprintf(stderr, "Error: Internal error UN-EX:INT:%d\n", expr->type);
    exit(1);
}
struct Expression *execute_body(struct Body *body) {
    resolve_includes(body);
    for (int i = 0; i < body->num_lines; i++) {
        struct Line *line = body->lines[i];
        if (line->type == EXPRESSION) {
            struct Result result = eval_expr(line->expression, body);
            if (result.is_new) free_expr(result.value);
        } else if (line->type == RETURN) {
            if (line->return_stmt->value == NULL) {
                struct Expression *end = malloc(sizeof(struct Expression));
                end->type = _RETURN;
                return end;
            }
            struct Result result = eval_expr(line->return_stmt->value, body);
            if (!result.is_new) result.value = duplicate_expr(result.value);
            return result.value;
        } else if (line->type == BREAK || line->type == CONTINUE) {
            struct Expression *expr = malloc(sizeof(struct Expression));
            expr->type = line->type == BREAK ? _BREAK : _CONTINUE;
            return expr;
        } else if (line->type == WHILE) {
            struct Body *old_owner = line->while_loop->body->owner;
            line->while_loop->body->owner = body;
            while (expr_to_bool(line->while_loop->condition, body)) {
                struct Expression *result = execute_body(line->while_loop->body);
                if (result->type == _BREAK) {
                    free_expr(result);
                    break;
                }
                if (result->type != _CONTINUE && result->type != EMPTY) {
                    line->while_loop->body->owner = old_owner;
                    return result;
                }
                free_expr(result);
            }
            line->while_loop->body->owner = old_owner;
        } else if (line->type == IF) {
            for (int l = 0; l < line->if_else->num_branches; l++) {
                if (expr_to_bool(line->if_else->branches[l]->condition, body)) {
                    struct Body *old_owner = line->if_else->branches[l]->body->owner;
                    line->if_else->branches[l]->body->owner = body;
                    struct Expression *result = execute_body(line->if_else->branches[l]->body);
                    line->if_else->branches[l]->body->owner = old_owner;
                    if (result->type != EMPTY) return result;
                    free_expr(result);
                    break;
                }
            }
        } else if (line->type == FOR) {
            struct Body *old_owner = line->for_loop->body->owner;
            line->for_loop->body->owner = body;
            if (line->for_loop->iterable->type == BIN_OP && strlen(line->for_loop->iterable->bin_op->op) == 2 && strcmp(line->for_loop->iterable->bin_op->op, "..") == 0) {
                struct Result left= eval_expr(line->for_loop->iterable->bin_op->left, body);
                struct Result right= eval_expr(line->for_loop->iterable->bin_op->right, body);
                if (left.value->type != NUM_LIT || right.value->type != NUM_LIT) {
                    fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Operator '..' not supported for these types: \x1b[31m%s\x1b[0m, \x1b[31m%s\x1b[0m\n", expr_to_str(left.value, body), expr_to_str(right.value, body));
                    exit(1);
                }
                int64_t l = left.value->num_lit->value;
                int64_t r = right.value->num_lit->value;
                int64_t len = (r > l ? r - l : l - r) + 1;
                for (int n = 0; n < len; n++) {
                    struct Variable *var = get_var(line->for_loop->body, line->for_loop->iterator);
                    if (var->value != NUM_LIT) {
                        free_expr(var->value);
                        var->value = malloc(sizeof(struct Expression));
                        var->value->type = NUM_LIT;
                        var->value->num_lit = malloc(sizeof(struct NumberLiteral));
                    }
                    var->value->num_lit->value = r > l ? l + n : l - n;
                    struct Expression *result = execute_body(line->for_loop->body);
                    if (result->type == _BREAK) {
                        free_expr(result);
                        break;
                    }
                    if (result->type != _CONTINUE && result->type != EMPTY) {
                        line->for_loop->body->owner = old_owner;
                        return result;
                    }
                    free_expr(result);
                }
                line->for_loop->body->owner = old_owner;
                continue;
            }
            struct RawList *list;
            struct Result iterable = eval_expr(line->for_loop->iterable, body);
            if (!iterable.is_new) iterable.value = duplicate_expr(iterable.value);
            if (iterable.value->type == RAW_LIST) list = iterable.value->raw_list;
            else if (iterable.value->type == TUPLE) list = iterable.value->tuple->content;
            else if (iterable.value->type == ARRAY) list = iterable.value->array->content;
            else {
                fprintf(stderr, "\x1b[31;1mERROR:\x1b[0;22m Cannot iterate through non-list '\x1b[31m%s\x1b[0m'\n", expr_to_str(iterable.value, body));
                exit(1);
            }
            for (int n = 0; n < list->len; n++) {
                struct Variable *var = get_var(line->for_loop->body, line->for_loop->iterator);
                free_expr(var->value);
                var->value = list->elements[n];
                if (!iterable.is_new) var->value = duplicate_expr(var->value);
                struct Expression *result = execute_body(line->for_loop->body);
                if (result->type == _BREAK) {
                    free_expr(result);
                    break;
                }
                if (result->type != _CONTINUE && result->type != EMPTY) {
                    line->for_loop->body->owner = old_owner;
                    if (iterable.is_new) free_expr(iterable.value);
                    return result;
                }
                free_expr(result);
            }
            line->for_loop->body->owner = old_owner;
            if (iterable.is_new) {
                free(list->elements);
                free(list);
                if (iterable.value->type == TUPLE) free(iterable.value->tuple);
                else if (iterable.value->type == ARRAY) free(iterable.value->array);
                free(iterable.value);
            }
        }
    }
    struct Expression *expr = malloc(sizeof(struct Expression));
    expr->type = EMPTY;
    return expr;
}
