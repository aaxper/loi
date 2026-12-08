#define _POSIX_C_SOURCE 200809L

#include "parser.h"

#include <fcntl.h>
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int root_dir = -1;
char *read_file(const char *name) {
    int base = root_dir;

    if (root_dir == -1) {
        char *copy = strdup(name);
        if (!copy) return NULL;

        root_dir = open(dirname(copy), O_RDONLY);
        free(copy);
        if (root_dir == -1) return NULL;

        base = AT_FDCWD;
    }

    int fd = openat(base, name, O_RDONLY);
    FILE *f = fdopen(fd, "r");
    if (!f) {
        close(fd);
        return NULL;
    }

    char *content = NULL;
    long length = 0;

    if (fseek(f, 0, SEEK_END) == 0 && (length = ftell(f)) >= 0 &&
        fseek(f, 0, SEEK_SET) == 0 && (content = malloc(length + 1))) {
        if (fread(content, 1, length, f) == (size_t) length) {
            content[length] = '\0';
        } else {
            free(content);
            content = NULL;
        }
    }

    fclose(f);
    return content;
}

int num_files = 0;
char **paths;
struct Body **bodies;

struct Body *body_from_path(char *path) {
    for (int i = 0; i < num_files; i++) if (!strcmp(path, paths[i])) return bodies[i];
    char *src = read_file(path);
    if (src == NULL) return NULL;
    init_lexer(src);
    struct Body *body = parse_body(0, NULL);
    free_lexer();
    free(src);
    paths = realloc(paths, (num_files + 1) * sizeof(char *));
    bodies = realloc(bodies, (num_files + 1) * sizeof(struct Body *));
    paths[num_files] = path;
    bodies[num_files] = body;
    num_files++;
    return body;
}

void free_files() {
    for (int i = 0; i < num_files; i++) free_body(bodies[i], false);
    free(bodies);
    free(paths);
    num_files = 0;
}
