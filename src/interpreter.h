#pragma once

#include "ast.h"

struct Result {
    struct Expression *value;
    bool is_new;
};

struct Variable *cache_var(struct Body *, struct VariableAccess *);
char *expr_to_str(struct Expression *, struct Body *);
struct Result eval_expr(struct Expression *, struct Body *);
struct Expression *execute_body(struct Body *);
