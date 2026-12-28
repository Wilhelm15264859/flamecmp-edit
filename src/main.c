#include <stdio.h>
#include <stdlib.h>

#include "flame/common.h"
#include "flame/lexer.h"
#include "flame/parser.h"

char* readfile (const char* path, usize* length) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) return NULL;
    char* content = NULL;
    if (fseek(file, 0, SEEK_END) != 0) goto end;
    long len = ftell(file);
    if (len < 0) goto end;
    usize ln = len;
    if (fseek(file, 0, SEEK_SET) != 0) goto end;
    content = calloc(ln + 1, sizeof(char));
    if (content == NULL) goto end;
    if (fread(content, sizeof(char), ln, file) < ln) {
        free(content);
        content = NULL;
        goto end;
    }
    if (length) *length = ln;
end:
    fclose(file);
    return content;
}

int main ( int argc, const char* const argv[]) {
    if (argc < 2) {
        fprintf(stderr, "No input files specified\n");
        return FAIL;
    }

    const char* filename = argv[argc - 1];
    usize len = 0;
    char* file = readfile(filename, &len);
    if (file == NULL) {
        fprintf(stderr, "File not found\n");
        return FAIL;
    }
    printf("%.*s\n", (int) len, file);
    usize tokenlength = 0;
    Token* tokens = NULL;
    status_t status = tokenize(file, len, &tokens, &tokenlength);
    if (status != OK) {
        fprintf(stderr, "LEXER ERROR\n");
        return status;
    } else if ((tokens == NULL || tokenlength == 0)) {
        fprintf(stderr, "File empty\n");
        return FAIL;
    }
    for (int i = 0; i < tokenlength; i++) {
        printf("token %s:%zu:%zu: '%.*s'\n", filename, tokens[i].line + 1, tokens[i].column + 1, (int) tokens[i].length, tokens[i].tokenstart);
    }
    
    free(file);
    free(tokens);

    return OK;
}