#pragma once
#ifndef FLAME_PARSER_H
#define FLAME_PARSER_H


enum TokenType {
   TOKEN_TYPE_NUMBER,
   TOKEN_TYPE_IDENTIFIER,
   TOKEN_TYPE_OPERATOR,
   TOKEN_TYPE_DELIMITER,
   TOKEN_TYPE_BRACKET,
    TOKEN_TYPE_MAX,
};

enum KeywordType {
    KEYWORD_TYPE_VAR = 0, // var
    KEYWORD_TYPE_STRUCT, // struct
    KEYWORD_TYPE_UNION, // union
    KEYWORD_TYPE_IMPORT, // import
    KEYWORD_TYPE_IF, // if
    KEYWORD_TYPE_ELSE, // else
    KEYWORD_TYPE_WHILE, // while
    KEYWORD_TYPE_FUNCTION, // fn
    KEYWORD_TYPE_NAMESPACE, // namespace
    KEYWORD_TYPE_USING, // using
    KEYWORD_TYPE_TRY, // try
    KEYWORD_TYPE_CATCH, // catch
    KEYWORD_TYPE_MATCH, // match
    KEYWORD_TYPE_COROUTINE, // co
    KEYWORD_TYPE_MAX,
};
enum OperatorType {
    OPERATOR_TYPE_MAX,
};
enum BracketType {
    BRACKET_TYPE_MAX,
};
enum DelimeterType {
    DELIMETER_TYPE_MAX,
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

typedef struct {
    char*  value;
    Node** nodes;
    size_t size;
} Node;

enum ErrorType {
    UNEXPECTED_SYMBOL
    //...
};

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

enum ErrorType parse(char* text, Node** out_node, void** out_error_struct);

#ifdef __cplusplus
}
#endif /* __cplusplus */


#endif /* FLAME_PARSER_H */