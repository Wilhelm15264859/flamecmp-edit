#include <stdio.h>
#include <stdlib.h>

#include "flame/common.h"
#include "flame/lexer.h"
#include "flame/option.h"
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
    if (parseopt(argc, argv) != OK) return FAIL;
    const char* filename = getfilename();
    usize len = 0;
    char* file = readfile(filename, &len);
    if (file == NULL) {
        fprintf(stderr, "File not found\n");
        return FAIL;
    }
    usize tokenlength = 0;
    Token* tokens = NULL;
    tokenize(file, len, &tokens, &tokenlength);
    
    Node* node = NULL;
    parse(tokens, tokenlength, &node);

    if (node) free(node);
    free(file);
    free(tokens);
    clearlinks();
    return OK;
}