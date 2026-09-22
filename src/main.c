#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "lexer.h"
#include "parser.h"

char *read_file(const char *name) {
    char *content = NULL;
    long length;
    FILE *f = fopen(name, "r");

    if (!f) {
        fprintf(stderr, "Error: Could not open file %s\n", name);
        return NULL;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fprintf(stderr, "Error: Could not seek to end of file %s\n", name);
        fclose(f);
        return NULL;
    }

    length = ftell(f);
    if (length < 0) {
        fprintf(stderr, "Error: Could not determine file size for %s\n", name);
        fclose(f);
        return NULL;
    }

    if (fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Error: Could not seek to beginning of file %s\n", name);
        fclose(f);
        return NULL;
    }

    content = malloc(length + 1);
    fread(content, 1, length, f);

    content[length] = '\0';
    fclose(f);
    return content;
}
void print_help() {
    printf(
        "\
Loi compiler \n\
Usage: loi [flags] [path] \n\
");
}

int main(int argc, char *argv[]) {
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

    char *source = read_file(input_path);
    if (source == NULL) return 1;
    init_lexer(source);

    struct Body *body = parse_body(0);

    free_body(body);
    free_lexer();
    free(source);

    return 0;
}
