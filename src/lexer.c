#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "flame/lexer.h"
#include "flame/common.h"


static void list_tokens(const Token* tokens, usize length);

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
static status_t consume_comment_line(Token* token, const char* code, usize length, usize cursorpos) {
    usize start = cursorpos;
    while (cursorpos < length && code[cursorpos] != '\n') {
        cursorpos ++;
    }
    token->type = -1;
    token->length = cursorpos - start;
    return OK;
}
static status_t consume_comment_block(Token* token, const char** pline, usize* line, usize* column, const char* code, usize length, usize cursorpos) {
    usize start = cursorpos;
    cursorpos += 2;
    bool done = false;
    while (cursorpos < length - 1) {
        if (code[cursorpos] == '*' && code[cursorpos + 1] == '/') {
            *column += 2;
            cursorpos += 2;
            done = true;
            break;
        }
        if (code[cursorpos] == '\n') {
            *pline = code + cursorpos + 1;
            (*line) ++;
            *column = 0;
        } else {
            (*column)++;
        }
        cursorpos++;
    }

    token->type = -1;
    token->length = cursorpos - start;
    return done ? OK : LEXER_FAIL;
}

static enum KeywordType getKeyword ( const char* word, usize length) {
    static const struct { const char* name; usize len; enum KeywordType kw; } kws[] = {
        {"var",       3, KEYWORD_TYPE_VAR},
        {"struct",    6, KEYWORD_TYPE_STRUCT},
        {"union",     5, KEYWORD_TYPE_UNION},
        {"import",    6, KEYWORD_TYPE_IMPORT},
        {"if",        2, KEYWORD_TYPE_IF},
        {"else",      4, KEYWORD_TYPE_ELSE},
        {"while",     5, KEYWORD_TYPE_WHILE},
        {"fn",        2, KEYWORD_TYPE_FUNCTION},
        {"namespace", 9, KEYWORD_TYPE_NAMESPACE},
        {"using",     5, KEYWORD_TYPE_USING},
        {"try",       3, KEYWORD_TYPE_TRY},
        {"catch",     5, KEYWORD_TYPE_CATCH},
        {"match",     5, KEYWORD_TYPE_MATCH},
        {"co",        2, KEYWORD_TYPE_COROUTINE},
    };
    for (usize i = 0; i < sizeof(kws) / sizeof(kws[0]); i++) {
        if (kws[i].len == length && strncmp(word, kws[i].name, length) == 0) {
            return kws[i].kw;
        }
    }
    return KEYWORD_TYPE_NONE;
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
    token->keyword = getKeyword(token->tokenstart, token->length);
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
    token->number = NUMBER_TYPE_DECIMAL;
    if (cursorpos + 1 < length && code[cursorpos] == '0' && (code[cursorpos + 1] == 'x' || code[cursorpos + 1] == 'X')) {
        isit = digits[2];
        base = 16;
        cursorpos += 2;
        token->number = NUMBER_TYPE_HEXODECIMAL;
    } else if (cursorpos + 1 < length && code[cursorpos + 1] == '#') {
        base = code[cursorpos] - '0';
        if (base < 2) return LEXER_FAIL;
        isit = digits[2];
        cursorpos += 2;
        token->number = NUMBER_TYPE_OTHER;
    } else if (cursorpos + 2 < length && is_digit(code[cursorpos + 1], 10) && code[cursorpos + 2] == '#') {
        base = (code[cursorpos] - '0') * 10 + (code[cursorpos + 1] - '0');
        if (base < 2 || base > 36) return LEXER_FAIL;
        isit = digits[2];
        cursorpos += 3;
        token->number = NUMBER_TYPE_OTHER;
    } else {
        has_prefix = false;
    }
    usize digitstart = cursorpos;
    while (cursorpos < length) {
        char curr = peek(code, cursorpos);
        if (curr == ':') {
            if (cursorpos + 1 < length && isit(code[cursorpos + 1], base)) {
                cursorpos += 2;
                continue;
            }
            break;
        }
        if (curr == '.' && base == 10 && !has_point) {
            if (cursorpos + 1 < length && is_digit(code[cursorpos + 1], 10)) {
                has_point = true;
                cursorpos += 2;
                continue;
            }
            break;
        }
        if (!isit(curr, base)) {
            break;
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
        token->number = NUMBER_TYPE_BINARY;
        cursorpos++; // поглощаем суффикс 'b'
    }
    if (cursorpos < length && (is_alpha(code[cursorpos]) || is_digit(code[cursorpos], 10) || code[cursorpos] == '_')) {
        return LEXER_FAIL;
    }

    token->length = cursorpos - start;
    token->type = TOKEN_TYPE_NUMBER;
    if (has_point) token->number = NUMBER_TYPE_FLOAT;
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
static const int token_map[128] = {
    ['('] = BRACKET_TYPE_ROUND_OPEN,
    [')'] = BRACKET_TYPE_ROUND_CLOSE,
    ['['] = BRACKET_TYPE_SQUARE_OPEN,
    [']'] = BRACKET_TYPE_SQUARE_CLOSE,
    ['{'] = BRACKET_TYPE_CURVY_OPEN,
    ['}'] = BRACKET_TYPE_CURVY_CLOSE,
    ['.'] = DELIMETER_TYPE_DOT,
    [':'] = DELIMETER_TYPE_COLON,
    ['+'] = OPERATOR_TYPE_ADD,
    ['-'] = OPERATOR_TYPE_SUBSTRACT,
    ['/'] = OPERATOR_TYPE_DEVIDE,
};
static const int token_double_map[128] = {
    ['.'] = DELIMETER_TYPE_DOT_DOT,
    [':'] = DELIMETER_TYPE_COLON_COLON,
    ['+'] = OPERATOR_TYPE_INC,
    ['-'] = OPERATOR_TYPE_DEC,
};
void applyToken(Token* token, enum TokenType type, int subtype, u32 length) {
    token->type = type;
    token->subtype = subtype;
    token->length = length;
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
        bool is_same = false;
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
        lasttoken.line = lineidx;
        lasttoken.column = column;
        lasttoken.linestart = line;
        lasttoken.tokenstart = cursor;
        switch (last) {
	    case '(': case ')':
        case '[': case ']':
        case '{': case '}':
            applyToken(&lasttoken, TOKEN_TYPE_BRACKET, token_map[last], 1);
            break;
        case '.': case ':':
            if (peek(code, idx + 1) == last) {
                applyToken(&lasttoken, TOKEN_TYPE_DELIMITER, token_double_map[last], 2);
            }
            else {
                applyToken(&lasttoken, TOKEN_TYPE_DELIMITER, token_map[last], 1);
            }
            break;
        case ';':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.delimeter = DELIMETER_TYPE_SEMICOLON;
            lasttoken.length = 1;
            break;
        case ',':
            lasttoken.type = TOKEN_TYPE_DELIMITER;
            lasttoken.delimeter = DELIMETER_TYPE_COMMA;
            lasttoken.length = 1;
            break;
        case '\'':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            lasttoken.operator = OPERATOR_TYPE_DEREF;
            lasttoken.length = 1;
            break;
        case '<': case '>':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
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
            is_eq = (peek(code, idx + 1) == '=');
            is_same = (peek(code, idx + 1) == last);
            bool is_arrow = (peek(code, idx + 1) == '>');
            if (is_same && last == '-') {
                applyToken(&lasttoken, TOKEN_TYPE_OPERATOR, token_double_map[last], 2);
                break;
            }
            else {
                switch (last) {
                    case '-': op = is_eq ? OPERATOR_TYPE_SUBSTRACT_EQUAL    : (is_arrow ? OPERATOR_TYPE_ARROW : OPERATOR_TYPE_SUBSTRACT); break;
                    case '=': op = is_eq ? OPERATOR_TYPE_EQUAL_EQUAL        : (is_arrow ? OPERATOR_TYPE_BOLD_ARROW : OPERATOR_TYPE_EQUAL); break;
                }
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + is_arrow + 1;
            break;
        case '+': 
        case '/':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            is_eq = (peek(code, idx + 1) == '=');
            is_same = (peek(code, idx + 1) == last);
            if (last == '/') {
                if (is_same) {
                    consume_comment_line(&lasttoken, code, codelength, idx);
                } else if (peek(code, idx + 1) == '*') {
                    if (consume_comment_block(&lasttoken, &line, &lineidx, &column, code, codelength, idx) == LEXER_FAIL) {
                        print_lexer_error(code, codelength, line, lineidx, column, idx);
                        free(arr.data);
                        return LEXER_FAIL;
                    }
                    idx += lasttoken.length;
                    continue;
                } else if (is_eq) {
                    applyToken(&lasttoken, TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEVIDE_EQUAL, 2);
                } else {
                    applyToken(&lasttoken, TOKEN_TYPE_OPERATOR, token_map[last], 1);
                }
                break;
            } else if (is_same && last == '+') {
                applyToken(&lasttoken, TOKEN_TYPE_OPERATOR, token_double_map[last], 2);
                break;
            } else {
                op = is_eq ? OPERATOR_TYPE_ADD_EQUAL : OPERATOR_TYPE_ADD;
            }
            lasttoken.operator = op;
            lasttoken.length = is_eq + 1;
            break;
        case '*':
        case '%':
        case '!': case '^': case '~':
            lasttoken.type = TOKEN_TYPE_OPERATOR;
            is_eq = (peek(code, idx + 1) == '=');
            switch (last) {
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
            lasttoken.line = lineidx;
            lasttoken.column = column;
            lasttoken.length = 0;
            lasttoken.linestart = line;
            if (is_alpha(last) || last == '_') {
                lasttoken.tokenstart = cursor;
                if (parseident(&lasttoken, code, codelength, idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                };
            } else if (is_digit(last, 10)) {
                lasttoken.tokenstart = cursor;
                if (parsenumber(&lasttoken, code, codelength, idx) != OK) {
                    print_lexer_error(code, codelength, lasttoken.linestart, lineidx, lasttoken.column, idx);
                    return LEXER_FAIL;
                };
            } else if (last == '"') {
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
        lasttoken.keyword = -1;
    }
    *ptokens = arr.data;
    *length = arr.count;
    list_tokens(*ptokens, *length);
    return OK;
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
static void list_tokens(const Token* tokens, usize length) {
    for (int i = 0; i < length; i++) {
        const Token* t = &tokens[i];
        int sub = (t->type == TOKEN_TYPE_IDENTIFIER && t->keyword >= 0) ? t->keyword : t->subtype;

        printf("[%3zu ] %3zu:%-3zu | %-8s (sub:%2d) | '%.*s'\n",
            (usize) i,
            (usize) t->line + 1,
            (usize) t->column + 1,
            token_type_name(t),
            sub,
            (int)t->length,
            t->tokenstart);

    }
}