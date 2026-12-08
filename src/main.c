#include <stdio.h>
#include <string.h>

int argc;
char **argv;

#include "ast.h"
#include "file_handler.h"
#include "interpreter.h"

void print_help() {
    printf(
        "\
Loi compiler \n\
Usage: loi [flags] [path] \n\
");
}

int main(int _argc, char *_argv[]) {
    argc = _argc;
    argv = _argv;

#ifndef DEBUG
    if (argc == 1) {
        print_help();
        return 0;
    }
#endif

    char *input_path = NULL;

    if (argc > 1)
        input_path = argv[1];

    if (!input_path) {
#ifndef DEBUG
        printf("Error: Invalid usage\n");
        print_help();
        return 1;
#else
        input_path = "test/test.loi";
#endif
    }

    struct Body *body = body_from_path(input_path);
    struct Expression *result = execute_body(body);
    free_expr(result);

    free_files();

    return 0;
}
