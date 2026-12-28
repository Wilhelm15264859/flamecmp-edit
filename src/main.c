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

static inline bool is_kw(const Token* t, enum KeywordType kw) {
    return t->type == TOKEN_TYPE_IDENTIFIER && t->keyword == kw;
}

static inline bool is_ident(const Token* t) {
    return t->type == TOKEN_TYPE_IDENTIFIER && t->keyword == KEYWORD_TYPE_NONE;
}
static inline bool is_any_kw(const Token* t) {
    return t->type == TOKEN_TYPE_IDENTIFIER && t->keyword != KEYWORD_TYPE_NONE;
}

static const char* token_type_name(const Token* t) {
    if (is_any_kw(t)) return "KEYWORD";
    switch (t->type) {
        case TOKEN_TYPE_IDENTIFIER: return "IDENT";
        case TOKEN_TYPE_NUMBER:     return "NUMBER";
        case TOKEN_TYPE_STRING:     return "STRING";
        case TOKEN_TYPE_OPERATOR:   return "OP";
        case TOKEN_TYPE_BRACKET:    return "BRACKET";
        case TOKEN_TYPE_DELIMITER:  return "DELIM";
        default:                    return "UNKNOWN";
    }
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
        const Token* t = &tokens[i];
        int sub = (t->type == TOKEN_TYPE_IDENTIFIER && t->keyword >= 0) ? t->keyword : t->subtype;

        printf("[%3zu] %s:%-3zu:%-3zu | %-8s (sub:%2d) | '%.*s'\n",
            i,
            filename,
            t->line + 1,
            t->column + 1,
            token_type_name(t),
            sub,
            (int)t->length,
            t->tokenstart);

    }
    
    free(file);
    free(tokens);

    return OK;
}