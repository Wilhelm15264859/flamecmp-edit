#include <stdlib.h>
#include <stdio.h>
#include "flame/lexer.h"
#include "flame/common.h"


struct TokenNode {
    Token token;
    struct TokenNode* next;
};

int is_alpha( char c ) { return 'a' <= c && c <= 'z' || 'A' <= c && c <= 'Z'; }

int is_digit( char c, char base )       { return '0' <= c && c < '0' + (base < 10 ? base : 10); }
int is_hexodecimal( char c, char base ) { return is_digit(c, base) || ('a' <= c && c <= 'f') || ('A' <= c && c <= 'F'); }
int is_binary ( char c, char base )     { return c == '0' || c == '1'; }
int is_other ( char c, char base ) {
    if (base < 2 || base > 36) return 0;
    if (base <= 10) return is_digit(c, base);
    int limit = base - 10;
    return is_digit (c, base) ||
                    ('a' <= c && c < 'a' + limit) ||
                    ('A' <= c && c < 'A' + limit);
}
typedef int (*issomethingfn)(char c, char base);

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
static status_t parseident(Token* token, const char* code, usize length, usize* cursorpos) {
    usize start = *cursorpos;
    while (*cursorpos < length) {
        char curr = peek(code, *cursorpos);
        if (!is_alpha(curr) && !is_digit(curr, 10) && curr != '_') {
            break;
        }
        (*cursorpos)++;
    }
    token->length = *cursorpos - start;
    token->type = TOKEN_TYPE_IDENTIFIER;
    return OK;
}

static int parsestring(Token* token, const char* code, usize length, usize* cursorpos) {
    usize start = *cursorpos;
    (*cursorpos)++;
    while (*cursorpos < length) {
        char curr = peek(code, *cursorpos);
        if (curr == '"') {
            (*cursorpos)++;
            token->length = *cursorpos - start;
            token->type = TOKEN_TYPE_STRING;
            return OK;
        }
        if (curr == '\\') {
            (*cursorpos)++;
            if (*cursorpos >= length) return LEXER_FAIL;
        }
        (*cursorpos)++;
    }
    // File ended, string close not found
    return LEXER_FAIL;
}

static status_t parsenumber(Token* token, const char* code, usize length, usize* cursorpos) {
    usize start = *cursorpos;
    static const issomethingfn digits[3] = { is_binary, is_digit, is_other };
    issomethingfn isit = digits[1];
    int base = 10;
    bool has_prefix = true;
    if (*cursorpos + 1 < length && code[*cursorpos] == '0' && (code[*cursorpos + 1] == 'x' || code[*cursorpos + 1] == 'X')) {
        isit = digits[2];
        base = 16;
        (*cursorpos) += 2;
    } else if (*cursorpos + 1 < length && code[*cursorpos + 1] == '#') {
        base = code[*cursorpos] - '0';
        if (base < 2) return LEXER_FAIL;
        isit = digits[2];
        (*cursorpos) += 2;
    } else if (*cursorpos + 2 < length && is_digit(code[*cursorpos + 1], 10) && code[*cursorpos + 2] == '#') {
        base = (code[*cursorpos] - '0') * 10 + (code[*cursorpos + 1] - '0');
        if (base < 2 || base > 36) return LEXER_FAIL;
        isit = digits[2];
        *cursorpos += 3;
    } else {
        has_prefix = false;
    }
    usize digitstart = *cursorpos;
    while (*cursorpos < length) {
        char curr = peek(code, *cursorpos);
        if (!isit(curr, base) && curr != ':') {
            break;
        }
        (*cursorpos)++;
    }
    
    if (*cursorpos == digitstart) return LEXER_FAIL;

    if (!has_prefix && *cursorpos < length &&
        (code[*cursorpos] == 'b' || code[*cursorpos] == 'B')) {
        for (usize i = digitstart; i < *cursorpos; i++) {
            if (!(is_binary(code[i], 2) || code[i] == '_')) {
                return LEXER_FAIL; // например, 102b — недопустимая цифра '2'
            }
        }
        (*cursorpos)++; // поглощаем суффикс 'b'
    }
    if (*cursorpos < length && (is_alpha(code[*cursorpos]) || is_digit(code[*cursorpos], 10) || code[*cursorpos] == '_')) {
        return LEXER_FAIL;
    }

    token->length = *cursorpos - start;
    token->type = TOKEN_TYPE_NUMBER;
    return OK;
}
static int pushEnd (struct TokenNode** phead, struct TokenNode** ptail, Token token, usize* count) {
    struct TokenNode* node = calloc(1, sizeof(struct TokenNode));
    if (!node) return LEXER_FAIL;
    node->token = token;
    node->next = NULL;
    
    if (!*ptail) {
        *phead = *ptail = node;
    } else {
        (*ptail)->next = node;
        *ptail = node;
    }
    if (count) (*count)++;
    return OK;
}
static void print_lexer_error(
    const char* code, usize codelength, const char* linestart,
    usize lineidx, usize token_start_idx, usize err_idx
) {
    const char* lineend = linestart;
    const char* codeend = code + codelength;
    while (lineend < codeend && *lineend != '\n' && *lineend != '\r') {
        lineend++;
    }

    usize col = (usize)((code + err_idx) - linestart);
    if (err_idx < codelength) {
        char bad = code[err_idx];
        fprintf(stderr, "Unexpected char '%c' (0x%02x) at %zu:%zu\n",
                bad, (u8)bad, lineidx + 1, col + 1);
    } else {
        fprintf(stderr, "Unexpected end of file at %zu:%zu\n",
                lineidx + 1, col + 1);
    }

    fprintf(stderr, "%.*s\n", (int)(lineend - linestart), linestart);
    for (usize i = 0; i < col; i++) {
        if (i < token_start_idx) fprintf(stderr, " ");
        else fprintf(stderr, "~");
    }
    fprintf(stderr, "^\n");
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
    struct TokenNode* head = NULL;
    struct TokenNode* tail = NULL;
    usize tokencount = 0;

    const char* line = code;
    usize lineidx = 0, column = 0;
    Token lasttoken;
    lasttoken.linestart = code;
    lasttoken.tokenstart = code;
    for (usize idx = 0; idx < codelength;) {
        char last = peek(code, idx);
        const char* cursor = code + idx;
        bool ready = false;
        switch (last) {
        case '\n':
            idx ++;
            line = code + idx;
            lineidx += 1;
            column = 0;
            break;
        case '\r':
            idx++;
            break;
        case '\t':
            idx++;
            column += 4;
            break;
        case ' ':
            idx++;
            column++;
            break;
        default:
            if (is_alpha(last) || last == '_') {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor;
                if (parseident(&lasttoken, code, codelength, &idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                } else ready = true;
            } else if (is_digit(last, 10)) {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor;
                if (parsenumber(&lasttoken, code, codelength, &idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                } else ready = true;
            } else if (last == '"') {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor;
                if (parsestring(&lasttoken, code, codelength, &idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                } else ready = true;
            } else {
                print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                return LEXER_FAIL;
            }
        }
        if (ready) {
            column += lasttoken.length;
            pushEnd(&head, &tail, lasttoken, &tokencount);
        }
    }
    Token* tokens = calloc(tokencount, sizeof(Token));
    if (!tokens && tokencount > 0) {
        return LEXER_FAIL;
    } else if (tokencount == 0) {
        *ptokens = NULL;
        *length = 0;
        return OK;
    }
    usize cursor = 0;
    for (struct TokenNode* node = head; node;) {
        tokens[cursor++] = node->token;
        struct TokenNode* next = node->next;
        free(node);
        node = next;
    }
    *ptokens = tokens;
    *length = tokencount;
    return OK;
}