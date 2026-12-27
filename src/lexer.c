#include <stdio.h>
#include "flame/lexer.h"
#include "flame/common.h"


struct TokenNode {};

int is_digit( char c ) { return '0' <= c && c <= '9'; }
int is_alpha( char c ) { return 'a' <= c && c <= 'z' || 'A' <= c && c <= 'Z'; }

static char peek(const char* code, usize cursor) {
    return code[cursor];
}
static char advance(const char* code, usize* pcursor) {
    char c = code[*pcursor];
    if (c != '\0') {
        (*pcursor)++;
    }
    return c;
}
status_t tokenize(const char* code, usize codelength, Token** ptokens, usize* length) { 
    if (code == NULL || codelength == 0) {
        fprintf(stderr, "No code provided\n");
        return LEXER_FAIL;
    }
    if (ptokens == NULL || length == NULL) {
        fprintf(stderr, "No output provided\n");
        return LEXER_FAIL;
    }
    const char* line = code;
    for (int i = 0; i < codelength;) {
        char last = peek(code, i);
        const char* cursor = code + i;
        Token lasttoken;
        bool ready = false;
        switch (last) {
        case '\n':
            line = code + i;
        case '\t': case ' ':
            break;
        default:
            if (is_alpha(last) || last == '_') {
                // STRING
            }
            else if (is_digit(last)) {
                // NUMBER
            }
        }
        
    }

    return OK;
}