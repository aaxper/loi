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
    int returns_object;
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
    BIN_OP,
    MEMBER,
    INDEX,
    REF,
    DEREF,
    RAW_LIST,
    TUPLE,
    ARRAY
};
struct Expression {
    enum ExpressionType type;
    union {
        struct NumberLiteral *num_lit;
        struct StringLiteral *str_lit;
        struct VariableAccess *var;
        struct Builtin *builtin;
        struct FunctionCall *call;
        struct BinaryOperation *bin_op;
        struct MemberAccess *member;
        struct IndexAccess *index;
        struct Reference *ref;
        struct Dereference *deref;
        struct RawList *raw_list;
        struct Tuple *tuple;
        struct Array *array;
    };
};

struct Variable {
    char *name;
    struct Expression *type;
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
    RETURN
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
    struct Variable **args;
    struct Line *header;
    struct Body *body;
};

void free_body(struct Body *);
