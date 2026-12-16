#include "ast.h"
#include "interpreter.h"

#include <stdbit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void free_expr(struct Expression *expr) {
    if (expr->type == NUM_LIT) {
        free(expr->num_lit);
    } else if (expr->type == STR_LIT) {
        free(expr->str_lit->value);
        free(expr->str_lit);
    } else if (expr->type == VAR) {
        free(expr->var->name);
        free(expr->var);
    } else if (expr->type == BUILTIN) {
        free(expr->builtin->name);
        free(expr->builtin);
    } else if (expr->type == CALL) {
        free_expr(expr->call->callee);
        for (int i = 0; i < expr->call->args->len; i++)
            free_expr(expr->call->args->elements[i]);
        free(expr->call->args->elements);
        free(expr->call->args);
        free(expr->call);
    } else if (expr->type == VIRTUAL_CALL) {
        free_expr(expr->virtual_call->callee);
        for (int i = 0; i < expr->virtual_call->args->len; i++)
            free_expr(expr->virtual_call->args->elements[i]);
        free(expr->virtual_call->args->elements);
        free(expr->virtual_call->args);
        free(expr->virtual_call);
    } else if (expr->type == ASSIGNMENT) {
        free_expr(expr->assignment->target);
        free_expr(expr->assignment->value);
        free(expr->assignment->op);
        free(expr->assignment);
    } else if (expr->type == BIN_OP) {
        free(expr->bin_op->op);
        free_expr(expr->bin_op->left);
        free_expr(expr->bin_op->right);
        free(expr->bin_op);
    } else if (expr->type == MEMBER) {
        free_expr(expr->member->object);
        free_expr(expr->member->member);
        free(expr->member);
    } else if (expr->type == INDEX) {
        free_expr(expr->index->object);
        free_expr(expr->index->index);
        free(expr->index);
    } else if (expr->type == RAW_LIST) {
        for (int i = 0; i < expr->raw_list->len; i++)
            free_expr(expr->raw_list->elements[i]);
        free(expr->raw_list->elements);
        free(expr->raw_list);
    } else if (expr->type == TUPLE) {
        for (int i = 0; i < expr->tuple->content->len; i++)
            free_expr(expr->tuple->content->elements[i]);
        free(expr->tuple->content->elements);
        free(expr->tuple->content);
        free(expr->tuple);
    } else if (expr->type == ARRAY) {
        for (int i = 0; i < expr->array->content->len; i++)
            free_expr(expr->array->content->elements[i]);
        free(expr->array->content->elements);
        free(expr->array->content);
        free(expr->array);
    } else if (expr->type == QUERY) {
        free_expr(expr->query->target);
        free(expr->query);
    } else if (expr->type == OBJECT) {
        free_obj(expr->object, true);
    } else if (expr->type != VOID && expr->type != EMPTY && expr->type != _CONTINUE && expr->type != _BREAK && expr->type != _RETURN) {
        // Internal error: Unknown expression - ast.c
        fprintf(stderr, "Error: Internal error UN-EX:AST:%d\n", expr->type);
        exit(1);
    }
    free(expr);
}
void free_line(struct Line *line) {
    if (line->type == EXPRESSION) {
        free_expr(line->expression);
    } else if (line->type == IF) {
        for (int i = 0; i < line->if_else->num_branches; i++) {
            free_expr(line->if_else->branches[i]->condition);
            free_body(line->if_else->branches[i]->body, false);
            free(line->if_else->branches[i]);
        }
        free(line->if_else->branches);
        free(line->if_else);
    } else if (line->type == WHILE) {
        free_expr(line->while_loop->condition);
        free_body(line->while_loop->body, false);
        free(line->while_loop);
    } else if (line->type == FOR) {
        free(line->for_loop->iterator->name);
        free(line->for_loop->iterator);
        free_expr(line->for_loop->iterable);
        free_body(line->for_loop->body, false);
        free(line->for_loop);
    } else if (line->type == RETURN) {
        if (line->return_stmt->value != NULL) free_expr(line->return_stmt->value);
        free(line->return_stmt);
    } else if (line->type != CONTINUE && line->type != BREAK) {
        // Internal error: Unknown line - ast.c
        fprintf(stderr, "Error: Internal error UN-LI:AST:%d\n", line->type);
        exit(1);
    }
    free(line);
}
void free_body(struct Body *body, bool from_expr) {
    if (!from_expr) free(body->cache_keys);
    free(body->cache_vals);
    for (int i = 0; i < body->num_variables; i++) {
        if (!from_expr) free(body->variables[i]->name);
        free_expr(body->variables[i]->value);
        free(body->variables[i]);
    };
    free(body->variables);
    for (int i = 0; i < body->num_objects; i++) free_obj(body->objects[i], from_expr || body->objects[i]->body->owner != body);
    free(body->objects);
    if (from_expr) {
        for (int i = 0; i < body->num_lines; i++) {
            if (body->lines[i]->type == IF) {
                for (int j = 0; j < body->lines[i]->if_else->num_branches; j++) {
                    free_body(body->lines[i]->if_else->branches[j]->body, true);
                    free(body->lines[i]->if_else->branches[j]);
                }
                free(body->lines[i]->if_else->branches);
                free(body->lines[i]->if_else);
                free(body->lines[i]);
            } else if (body->lines[i]->type == WHILE) {
                free_body(body->lines[i]->while_loop->body, true);
                free(body->lines[i]->while_loop);
                free(body->lines[i]);
            } else if (body->lines[i]->type == FOR) {
                free_body(body->lines[i]->for_loop->body, true);
                free(body->lines[i]->for_loop);
                free(body->lines[i]);
            }
        }
        free(body->lines);
    } else {
        for (int i = 0; i < body->num_includes; i++) free(body->includes[i]);
        free(body->includes);
        for (int i = 0; i < body->num_lines; i++)
            free_line(body->lines[i]);
        free(body->lines);
    }
    free(body);
}
void free_obj(struct Object *obj, bool from_expr) {
    if (!from_expr) {
        for (int i = 0; i < obj->num_args; i++) free(obj->params[i]);
        free(obj->params);
        if (obj->header) free_line(obj->header);
        free(obj->name);
    }
    free_body(obj->body, from_expr);
    free(obj);
}

struct Object *duplicate_obj(struct Object *obj) {
    struct Object *obj2 = malloc(sizeof(struct Object));
    obj2->name = obj->name;
    obj2->is_private = obj->is_private;
    obj2->num_args = obj->num_args;
    obj2->header = obj->header;
    obj2->body = duplicate_body(obj->body);
    obj2->params = obj->params;
    return obj2;
}
struct Body *duplicate_body(struct Body *body) {
    struct Body *body2 = malloc(sizeof(struct Body));
    body2->has_includes = body->has_includes;
    body2->cache_keys = body->cache_keys;
    body2->cache_vals = calloc(body->cache_size, sizeof(struct Variable *));
    body2->cache_size = body->cache_size;
    body2->owner = body->owner;
    body2->num_includes = body->num_includes;
    body2->includes = body->includes;
    body2->num_variables = body->num_variables;
    body2->variables = malloc(body2->num_variables * sizeof(struct Variable *));
    for (int i = 0; i < body2->num_variables; i++) {
        body2->variables[i] = malloc(sizeof(struct Variable));
        body2->variables[i]->is_private = body->variables[i]->is_private;
        body2->variables[i]->is_variadic = body->variables[i]->is_variadic;
        body2->variables[i]->name = body->variables[i]->name;
        body2->variables[i]->value = duplicate_expr(body->variables[i]->value);

        struct Expression *value = body2->variables[i]->value;
        if (value->type == OBJECT) {
            if (value->object->body->owner == body)
                value->object->body->owner = body2;
        } else if (value->type == TUPLE) {
            for (int j = 0; j < value->tuple->content->len; j++) {
                struct Expression *el = value->tuple->content->elements[j];
                if (el->type == OBJECT && el->object->body->owner == body)
                   el->object->body->owner = body2;
            }
        } else if (value->type == ARRAY) {
            for (int j = 0; j < value->array->content->len; j++) {
                struct Expression *el = value->array->content->elements[j];
                if (el->type == OBJECT && el->object->body->owner == body)
                   el->object->body->owner = body2;
            }
        } else if (value->type == RAW_LIST) {
            for (int j = 0; j < value->raw_list->len; j++) {
                struct Expression *el = value->raw_list->elements[j];
                if (el->type == OBJECT && el->object->body->owner == body)
                   el->object->body->owner = body2;
            }
        }
    }
    body2->num_objects = body->num_objects;
    body2->objects = malloc(body->num_objects * sizeof(struct Object *));
    for (int i = 0; i < body->num_objects; i++) {
        body2->objects[i] = duplicate_obj(body->objects[i]);
        body2->objects[i]->body->owner = body2;
    }
    body2->num_lines = body->num_lines;
    body2->lines = malloc(body->num_lines * sizeof(struct Line *));
    for (int i = 0; i < body2->num_lines; i++) {
        if (body->lines[i]->type == IF) {
            body2->lines[i] = malloc(sizeof(struct Line));
            body2->lines[i]->type = IF;
            body2->lines[i]->if_else = malloc(sizeof(struct IfElse));
            body2->lines[i]->if_else->num_branches = body->lines[i]->if_else->num_branches;
            body2->lines[i]->if_else->branches = malloc(body2->lines[i]->if_else->num_branches * sizeof(struct IfStatement *));
            for (int j = 0; j < body2->lines[i]->if_else->num_branches; j++) {
                body2->lines[i]->if_else->branches[j] = malloc(sizeof(struct IfStatement));
                body2->lines[i]->if_else->branches[j]->condition = body->lines[i]->if_else->branches[j]->condition;
                body2->lines[i]->if_else->branches[j]->body = duplicate_body(body->lines[i]->if_else->branches[j]->body);
                body2->lines[i]->if_else->branches[j]->body->owner = body2;
            }
        } else if (body->lines[i]->type == WHILE) {
            body2->lines[i] = malloc(sizeof(struct Line));
            body2->lines[i]->type = WHILE;
            body2->lines[i]->while_loop = malloc(sizeof(struct While));
            body2->lines[i]->while_loop->condition = body->lines[i]->while_loop->condition;
            body2->lines[i]->while_loop->body = duplicate_body(body->lines[i]->while_loop->body);
            body2->lines[i]->while_loop->body->owner = body2;
        } else if (body->lines[i]->type == FOR) {
            body2->lines[i] = malloc(sizeof(struct Line));
            body2->lines[i]->type = FOR;
            body2->lines[i]->for_loop = malloc(sizeof(struct For));
            body2->lines[i]->for_loop->iterable = body->lines[i]->for_loop->iterable;
            body2->lines[i]->for_loop->iterator = body->lines[i]->for_loop->iterator;
            body2->lines[i]->for_loop->body = duplicate_body(body->lines[i]->for_loop->body);
            body2->lines[i]->for_loop->body->owner = body2;
        } else body2->lines[i] = body->lines[i];
    }
    return body2;
}
struct Expression *duplicate_expr(struct Expression *expr) {
    if (expr->type == NUM_LIT) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = NUM_LIT;
        dup->num_lit = malloc(sizeof(struct NumberLiteral));
        dup->num_lit->value = expr->num_lit->value;
        return dup;
    } else if (expr->type == STR_LIT) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = STR_LIT;
        dup->str_lit = malloc(sizeof(struct StringLiteral));
        uint32_t len = strlen(expr->str_lit->value) + 1;
        dup->str_lit->value = malloc(stdc_bit_ceil(len) * sizeof(char));
        memcpy(dup->str_lit->value, expr->str_lit->value, len);
        return dup;
    } else if (expr->type == VOID) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = VOID;
        return dup;
    } else if (expr->type == OBJECT) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = OBJECT;
        dup->object = duplicate_obj(expr->object);
        return dup;
    } else if (expr->type == BUILTIN) {
        struct Expression *dup = malloc(sizeof(struct Expression));
        dup->type = BUILTIN;
        dup->builtin = malloc(sizeof(struct Builtin));
        uint32_t len = strlen(expr->builtin->name) + 1;
        dup->builtin->name = malloc(stdc_bit_ceil(len) * sizeof(char));
        memcpy(dup->builtin->name, expr->builtin->name, len);
        return dup;
    } else {
        // we do a little trolling
        return eval_expr(expr, NULL).value;
    }
    printf(":(\n");
    exit(1);
}
