#include "ast.h"

#include <stdio.h>
#include <stdlib.h>

void free_expr(struct Expression *expr) {
    if (expr->type == NUM_LIT) {
        free(expr->num_lit);
    } else if (expr->type == STR_LIT) {
        free(expr->str_lit);
    } else if (expr->type == VAR) {
        free(expr->var);
    } else if (expr->type == BUILTIN) {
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
        free(expr->member->member);
        free(expr->member);
    } else if (expr->type == INDEX) {
        free_expr(expr->index->object);
        free_expr(expr->index->index);
        free(expr->index);
    } else if (expr->type == REF) {
        free_expr(expr->ref->object);
        free(expr->ref);
    } else if (expr->type == DEREF) {
        free_expr(expr->deref->object);
        free(expr->deref);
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
    } else {
        // Internal error: Unknown expression - ast.c
        printf("Error: Internal error UN-EX:AST:%d\n", expr->type);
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
            free_body(line->if_else->branches[i]->body);
            free(line->if_else->branches[i]);
        }
        free(line->if_else->branches);
        free(line->if_else);
    } else if (line->type == WHILE) {
        free_expr(line->while_loop->condition);
        free_body(line->while_loop->body);
        free(line->while_loop);
    } else if (line->type == FOR) {
        free_expr(line->for_loop->iterator);
        free_expr(line->for_loop->iterable);
        free_body(line->for_loop->body);
        free(line->for_loop);
    } else if (line->type == RETURN) {
        free_expr(line->return_stmt->value);
        free(line->return_stmt);
    } else if (line->type != CONTINUE && line->type != BREAK) {
        // Internal error: Unknown line - ast.c
        printf("Error: Internal error UN-LI:AST:%d\n", line->type);
        exit(1);
    }
    free(line);
}
void free_body(struct Body *body) {
    free(body->includes);
    for (int i = 0; i < body->num_variables; i++) {
        free(body->variables[i]->name);
        free(body->variables[i]->value);
        free(body->variables[i]->type);
    }
    free(body->variables);
    for (int i = 0; i < body->num_objects; i++) {
        free(body->objects[i]->name);
        for (int j = 0; j < body->objects[i]->num_args; j++) {
            free(body->objects[i]->params[j]->name);
            if (body->objects[i]->params[j]->type) free_expr(body->objects[i]->params[j]->type);
            if (body->objects[i]->params[j]->value) free_expr(body->objects[i]->params[j]->value);
            free(body->objects[i]->params[j]);
        }
        free(body->objects[i]->params);
        if (body->objects[i]->header) {
            free_line(body->objects[i]->header);
        }
        free_body(body->objects[i]->body);
        free(body->objects[i]);
    }
    free(body->objects);
    for (int i = 0; i < body->num_lines; i++)
        free_line(body->lines[i]);
    free(body->lines);
    free(body);
}
