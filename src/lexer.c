#include <stdlib.h>
#include <stdio.h>
#include "flame/lexer.h"
#include "flame/common.h"

typedef struct {
    Token* data;
    usize count;
    usize capacity;
} TokenArray;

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
static status_t parseident(Token* token, const char* code, usize length, usize cursorpos) {
    usize start = cursorpos;
    while (cursorpos < length) {
        char curr = peek(code, cursorpos);
        if (!is_alpha(curr) && !is_digit(curr, 10) && curr != '_') {
            break;
        }
        cursorpos++;
    }
    token->length = cursorpos - start;
    token->type = TOKEN_TYPE_IDENTIFIER;
    return OK;
}

static int parsestring(Token* token, const char* code, usize length, usize cursorpos) {
    usize start = cursorpos;
    cursorpos++;
    while (cursorpos < length) {
        char curr = peek(code, cursorpos);
        if (curr == '"') {
            cursorpos++;
            token->length = cursorpos - start - 2;
            token->type = TOKEN_TYPE_STRING;
            return OK;
        }
        if (curr == '\\') {
            cursorpos++;
            if (cursorpos >= length) return LEXER_FAIL;
        }
        cursorpos++;
    }
    // File ended, string close not found
    return LEXER_FAIL;
}

static status_t parsenumber(Token* token, const char* code, usize length, usize cursorpos) {
    usize start = cursorpos;
    static const issomethingfn digits[3] = { is_binary, is_digit, is_other };
    issomethingfn isit = digits[1];
    int base = 10;
    bool has_prefix = true;
    bool has_point = false;
    if (cursorpos + 1 < length && code[cursorpos] == '0' && (code[cursorpos + 1] == 'x' || code[cursorpos + 1] == 'X')) {
        isit = digits[2];
        base = 16;
        cursorpos += 2;
    } else if (cursorpos + 1 < length && code[cursorpos + 1] == '#') {
        base = code[cursorpos] - '0';
        if (base < 2) return LEXER_FAIL;
        isit = digits[2];
        cursorpos += 2;
    } else if (cursorpos + 2 < length && is_digit(code[cursorpos + 1], 10) && code[cursorpos + 2] == '#') {
        base = (code[cursorpos] - '0') * 10 + (code[cursorpos + 1] - '0');
        if (base < 2 || base > 36) return LEXER_FAIL;
        isit = digits[2];
        cursorpos += 3;
    } else {
        has_prefix = false;
    }
    usize digitstart = cursorpos;
    while (cursorpos < length) {
        char curr = peek(code, cursorpos);
        if (!isit(curr, base) && (curr != ':' && curr != '.')) {
            break;
        }
        if (curr == '.') {
            if (!has_point) has_point = true;
            else break;
        }
        cursorpos++;
    }
    
    if (cursorpos == digitstart) return LEXER_FAIL;

    if (!has_prefix && cursorpos < length &&
        (code[cursorpos] == 'b' || code[cursorpos] == 'B')) {
        for (usize i = digitstart; i < cursorpos; i++) {
            if (!(is_binary(code[i], 2) || code[i] == ':')) {
                return LEXER_FAIL; // например, 102b — недопустимая цифра '2'
            }
        }
        cursorpos++; // поглощаем суффикс 'b'
    }
    if (cursorpos < length && (is_alpha(code[cursorpos]) || is_digit(code[cursorpos], 10) || code[cursorpos] == '_')) {
        return LEXER_FAIL;
    }

    token->length = cursorpos - start;
    token->type = TOKEN_TYPE_NUMBER;
    return OK;
}
static int pushEnd (TokenArray* arr, Token token) {
    if (arr->count >= arr->capacity) {
        usize new_cap = arr->capacity ? arr->capacity * 2 : 256;
        Token* new_data = realloc(arr->data, new_cap * sizeof(Token));
        if (!new_data) return LEXER_FAIL;
        arr->data = new_data;
        arr->capacity = new_cap;
    }
    arr->data[arr->count++] = token;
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
    TokenArray arr = {
        .capacity = 0,
        .count = 0,
        .data = NULL
    };

    const char* line = code;
    usize lineidx = 0, column = 0;
    Token lasttoken = {
        .type = -1,
        .delimeter = -1,
        .column = 0,
        .line = 0,
        .linestart = 0,
        .tokenstart = 0,
    };
    lasttoken.linestart = code;
    lasttoken.tokenstart = code;

    for (usize idx = 0; idx < codelength;) {
        bool is_eq = false;
        bool is_logic = false;
        enum OperatorType op;
        while (code[idx] == '\n' || code[idx] == ' ' || code[idx] == '\t' || code[idx] == '\r' ) {
            switch (code[idx]) {
            case '\n':
                idx++;
                line = code + idx;
                lineidx += 1;
                column = 0;
            
                break;
            case ' ':
                idx++;
                column++;
                break;
            case '\r':
                idx++;
                break;
            case '\t':
                idx++;
                column += 4;
                break;
            default: break;
            }
        }
        if (idx >= codelength) break;
        const char* cursor = code + idx;
        char last = peek(code, idx);
        printf("chr: %c\n", last);
        switch (last) {
	    case '(':// BRACKET_TYPE_ROUND_OPEN,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_ROUND_OPEN;
            lasttoken.length = 1;
            break;
	    case ')':// BRACKET_TYPE_ROUND_CLOSE,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_ROUND_CLOSE;
            lasttoken.length = 1;
            break;
	    case '[':// BRACKET_TYPE_SQUARE_OPEN,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_SQUARE_OPEN;
            lasttoken.length = 1;
            break;
	    case ']':// BRACKET_TYPE_SQUARE_CLOSE,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_SQUARE_CLOSE;
            lasttoken.length = 1;
            break;
	    case '{':// BRACKET_TYPE_CURVY_OPEN,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_CURVY_OPEN;
            lasttoken.length = 1;
            break;
	    case '}':// BRACKET_TYPE_CURVY_CLOSE,
            lasttoken.type = TOKEN_TYPE_BRACKET;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.bracket = BRACKET_TYPE_CURVY_CLOSE;
            lasttoken.length = 1;
            break;
        case '.':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.delimeter = DELIMETER_TYPE_DOT;
            lasttoken.length = 1;
            break;
        case ':':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.delimeter = peek(code, idx + 1) == last ? DELIMETER_TYPE_COLON_COLON : DELIMETER_TYPE_COLON;
            lasttoken.length = 1 + (peek(code, idx + 1) == last);
            break;
        case ';':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.delimeter = DELIMETER_TYPE_SEMICOLON;
            lasttoken.length = 1;
            break;
        case ',':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.delimeter = DELIMETER_TYPE_COMMA;
            lasttoken.length = 1;
            break;
        case '\'':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            lasttoken.delimeter = OPERATOR_TYPE_DEREF;
            lasttoken.length = 1;
            break;
        case '<': case '>':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            is_logic = (peek(code, idx + 1) != last);
            is_eq = (peek(code, idx + (!is_logic) + 1) == '=');
            switch (last)
            {
            case '<': op = (is_logic ? (is_eq ? OPERATOR_TYPE_LESS_EQUAL : OPERATOR_TYPE_LESS) : (is_eq ? OPERATOR_TYPE_BITWISE_SHIFTL_EQUAL : OPERATOR_TYPE_BITWISE_SHIFTL)); break;
            case '>': op = (is_logic ? (is_eq ? OPERATOR_TYPE_MORE_EQUAL : OPERATOR_TYPE_MORE) : (is_eq ? OPERATOR_TYPE_BITWISE_SHIFTR_EQUAL : OPERATOR_TYPE_BITWISE_SHIFTR)); break;
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + !is_logic + 1;
            break;
        case '|': case '&':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            is_logic = (peek(code, idx + 1) == last);
            is_eq = (peek(code, idx + is_logic + 1) == '=');
            switch (last)
            {
            case '|': op = is_logic ? (is_eq ? -1 : OPERATOR_TYPE_LOGIC_OR ) : (is_eq ? OPERATOR_TYPE_BITWISE_OR_EQUAL : OPERATOR_TYPE_BITWISE_OR); break;
            case '&': op = is_logic ? (is_eq ? -1 : OPERATOR_TYPE_LOGIC_AND) : (is_eq ? OPERATOR_TYPE_BITWISE_AND_EQUAL : OPERATOR_TYPE_BITWISE_AND); break;
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + is_logic + 1;
            break;
        case '-':
        case '=':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            is_eq = (peek(code, idx + 1) == '=');
            bool is_arrow = (peek(code, idx + 1) == '>');
            switch (last) {
                case '-': op = is_eq ? OPERATOR_TYPE_SUBSTRACT_EQUAL    : (is_arrow ? OPERATOR_TYPE_ARROW : OPERATOR_TYPE_SUBSTRACT); break;
                case '=': op = is_eq ? OPERATOR_TYPE_EQUAL_EQUAL        : (is_arrow ? OPERATOR_TYPE_BOLD_ARROW : OPERATOR_TYPE_EQUAL); break;
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + is_arrow + 1;
            break;
        case '+': case '*': case '/': case '%':
        case '!': case '^': case '~':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.linestart = line;
            lasttoken.tokenstart = cursor;
            is_eq = (peek(code, idx + 1) == '=');
            switch (last) {
                case '+': op = is_eq ? OPERATOR_TYPE_ADD_EQUAL          : OPERATOR_TYPE_ADD; break;
                case '*': op = is_eq ? OPERATOR_TYPE_MULTIPLY_EQUAL     : OPERATOR_TYPE_MULTIPLY; break;
                case '/': op = is_eq ? OPERATOR_TYPE_DEVIDE_EQUAL       : OPERATOR_TYPE_DEVIDE; break;
                case '%': op = is_eq ? OPERATOR_TYPE_DWR_EQUAL          : OPERATOR_TYPE_DWR; break;
                case '!': op = is_eq ? OPERATOR_TYPE_NOT_EQUAL          : OPERATOR_TYPE_LOGIC_NOT; break;
                case '<': op = is_eq ? OPERATOR_TYPE_LESS_EQUAL         : OPERATOR_TYPE_LESS;   break;
                case '>': op = is_eq ? OPERATOR_TYPE_MORE_EQUAL         : OPERATOR_TYPE_MORE;   break;
                case '^': op = is_eq ? OPERATOR_TYPE_BITWISE_XOR_EQUAL  : OPERATOR_TYPE_BITWISE_XOR; break;
                case '|': op = is_eq ? OPERATOR_TYPE_BITWISE_OR_EQUAL   : OPERATOR_TYPE_BITWISE_OR; break;
                case '&': op = is_eq ? OPERATOR_TYPE_BITWISE_AND_EQUAL  : OPERATOR_TYPE_BITWISE_AND; break;
                case '~': op = is_eq ? -1                               : OPERATOR_TYPE_BITWISE_NOT; break;
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + 1;
            break;
        default:
            if (is_alpha(last) || last == '_') {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor;
                if (parseident(&lasttoken, code, codelength, idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                };
            } else if (is_digit(last, 10)) {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor;
                if (parsenumber(&lasttoken, code, codelength, idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                };
            } else if (last == '"') {
                lasttoken.line = lineidx;
                lasttoken.column = column;
                lasttoken.length = 0;
                lasttoken.linestart = line;
                lasttoken.tokenstart = cursor + 1;
                if (parsestring(&lasttoken, code, codelength, idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                };
                idx += 2;
                column += 2;
            } else {
                print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                return LEXER_FAIL;
            }
        }
        column += lasttoken.length;
        idx += lasttoken.length;
        if (lasttoken.operator == -1 && lasttoken.type == TOKEN_TYPE_OPERATOR) {
            return LEXER_FAIL;
        }
        if (lasttoken.type != -1) {
            pushEnd(&arr, lasttoken);
        }
        lasttoken.length = 0;
        lasttoken.type = -1;
        lasttoken.linestart = 0;
        lasttoken.tokenstart = 0;
        lasttoken.delimeter = -1;
    }
    *ptokens = arr.data;
    *length = arr.count;
    return OK;
}