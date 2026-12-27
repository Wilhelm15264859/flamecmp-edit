#pragma once
#ifndef FLAME_PARSER_H
#define FLAME_PARSER_H


enum TokenType {
    /* vvv Token types here vvv */
    
    /* ^^^ Token types here ^^^ */
    TOKEN_TYPE_MAX,
};

typedef struct {
    unsigned int row, column;
    enum TokenType type;
    union {
        enum OperatorType operator;
        enum BracketType bracket;
        enum DelimeterType delimeter;
        enum KeywordType keyword;
    };
} Token;

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */



#ifdef __cplusplus
}
#endif /* __cplusplus */


#endif /* FLAME_PARSER_H */