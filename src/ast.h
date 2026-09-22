#pragma once

struct NumberLiteral {
    char *value;
};
struct StringLiteral {
    char *value;
};

struct VariableAccess {
    char *name;
};
struct Builtin {
    char *name;
};

struct FunctionCall {
    struct Expression *callee;
    struct RawList *args;
};
struct VirtualCall {
    struct Expression *callee;
    struct RawList *args;
};

struct Assignment {
    struct Expression *target;
    struct Expression *value;
    char *op;
};

struct BinaryOperation {
    char *op;
    struct Expression *left;
    struct Expression *right;
};
struct MemberAccess {
    struct Expression *object;
    char *member;
};
struct IndexAccess {
    struct Expression *object;
    struct Expression *index;
};

struct Reference {
    struct Expression *object;
};
struct Dereference {
    struct Expression *object;
};

struct RawList {
    int len;
    struct Expression **elements;
};
struct Tuple {
    struct RawList *content;
};
struct Array {
    struct RawList *content;
};

enum ExpressionType {
    NUM_LIT,
    STR_LIT,
    VAR,
    BUILTIN,
    CALL,
    VIRTUAL_CALL,
    ASSIGNMENT,
    BIN_OP,
    MEMBER,
    INDEX,
    REF,
    DEREF,
    RAW_LIST,
    TUPLE,
    ARRAY,
};
struct Expression {
    enum ExpressionType type;
    union {
        struct NumberLiteral *num_lit;
        struct StringLiteral *str_lit;
        struct VariableAccess *var;
        struct Builtin *builtin;
        struct FunctionCall *call;
        struct VirtualCall *virtual_call;
        struct Assignment *assignment;
        struct BinaryOperation *bin_op;
        struct MemberAccess *member;
        struct IndexAccess *index;
        struct Reference *ref;
        struct Dereference *deref;
        struct RawList *raw_list;
        struct Tuple *tuple;
        struct Array *array;
    };
    int start_pos;
    int end_pos;
};

struct Variable {
    char *name;
    struct Expression *type;
    struct Expression *value;
    int is_variadic;
    int is_private;
};

struct Body {
    int num_includes;
    char **includes;
    int num_variables;
    struct Variable **variables;
    int num_objects;
    struct Object **objects;
    int num_lines;
    struct Line **lines;
};

struct IfStatement {
    struct Expression *condition;
    struct Body *body;
};
struct IfElse {
    int num_branches;
    struct IfStatement **branches;
};

struct While {
    struct Expression *condition;
    struct Body *body;
};

struct For {
    struct Expression *iterator;
    struct Expression *iterable;
    struct Body *body;
};

struct Return {
    struct Expression *value;
};

enum LineType {
    EXPRESSION,
    IF,
    WHILE,
    FOR,
    RETURN,
    BREAK,
    CONTINUE
};
struct Line {
    enum LineType type;
    union {
        struct Expression *expression;
        struct IfElse *if_else;
        struct While *while_loop;
        struct For *for_loop;
        struct Return *return_stmt;
    };
};

struct Object {
    int is_private;
    char *name;
    int num_args;
    struct Variable **params;
    struct Line *header;
    struct Body *body;
};

void free_body(struct Body *);
void free_expr(struct Expression *);
