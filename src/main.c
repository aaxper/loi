#include <stdio.h>
#include <stdlib.h>

#include "lexer.h"

char *read_file(const char *name) {
    char *content;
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

int main(int argc, char *argv[]) {
    // if (argc == 1) {
    //     printf("Error: Missing input\n");
    //     return 1;
    // }

    // char *source = read_file(argv[1]);
    char *source;
    if (argc > 1) {
        source = read_file(argv[1]);
    } else {
        source = read_file("test/test.loi");
    }

    init_lexer(source);

    while (tok->tok_type != END) {
        char *token_str = pretty_print_token(tok);
        printf("%s\n", token_str);
        free(token_str);
        get_next_tok();
    }
    char *token_str = pretty_print_token(tok);
    printf("%s\n", token_str);
    free(token_str);

    clear_lexer();

    free(source);

    return 0;
}
