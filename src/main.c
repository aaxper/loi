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

    if (f) {
        fseek(f, 0, SEEK_END);
        length = ftell(f);
        fseek(f, 0, SEEK_SET);
        content = malloc(length + 1);
        if (content) {
            fread(content, 1, length, f);
            content[length] = '\0';
        }
        fclose(f);
    }
    return content;
}

void print_help() {
    printf(
        "\
Loi compiler \n\
Usage: loi [flags] [path]\n\
Available flags (disabled by default):\n\
    -O [path]   :      location for output file \n\
    -R          :      enable release-level optimizations \n\
    -I          :      output a .loir object file \n\
    -B          :      enforce a borrow checker \n\
");
}

int main(int argc, char *argv[]) {
    if (argc == 1) {
        print_help();
        return 0;
    }

    char *input_path = NULL;
    // Flags
    char *output_path = NULL;
    int output_loir = 0;
    int enable_optimizer = 0;
    int enforce_borrow_checker = 0;

    for (int i = 1; i < argc; i++) {
        if (strlen(argv[i]) != 2 || argv[i][0] != '-') {
            // Source file
            if (input_path) {
                printf("Error: Invalid usage\n");
                print_help();
                return 1;
            }
            input_path = argv[i];
            if (!output_path) {
                int len = strlen(input_path);
                output_path = calloc(1, len + 5);
                if (strcmp(".loi", input_path + len - 4))
                    strcpy(output_path, input_path);
                else
                    strncpy(output_path, input_path, len - 4);
#ifdef _WIN32
                strcpy(output_path + strlen(output_path), ".exe");
#else
                strcpy(output_path + strlen(output_path), ".out");
#endif
            }
        } else {
            // Flag
            if (argv[i][1] == 'O') {
                i++;
                if (i >= argc) {
                    printf("Error: Invalid usage\n");
                    print_help();
                    return 1;
                }
                output_path = strdup(argv[i]);
            } else if (argv[i][1] == 'R') {
                enable_optimizer = 1;
            } else if (argv[i][1] == 'I') {
                output_loir = 1;
            } else if (argv[i][1] == 'B') {
                enforce_borrow_checker = 1;
            } else {
                printf("Error: Unknown flag '%s'\n", argv[i]);
                print_help();
                return 1;
            }
        }
    }

    if (!input_path) {
        printf("Error: Invalid usage\n");
        print_help();
        return 1;
    }

    // char *source = read_file(argv[1]);
    char *source;
    if (argc > 1) {
        source = read_file(input_path);
    } else {
        source = read_file("test/test.loi");
    }

    init_lexer(source);

    struct Body *body = parse_file();

    free_body(body);
    clear_lexer();
    free(source);
    free(output_path);

    return 0;
}
