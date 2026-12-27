#pragma once
#ifndef FLAME_PARSER_H
#define FLAME_PARSER_H


enum TokenType {
    /* vvv Token types here vvv */
    
    /* ^^^ Token types here ^^^ */
    TOKEN_TYPE_MAX,
};

typedef struct {
    enum TokenType type;
} Token;

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */



#ifdef __cplusplus
}
#endif /* __cplusplus */


#endif /* FLAME_PARSER_H */