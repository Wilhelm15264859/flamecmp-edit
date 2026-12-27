#pragma once
#ifndef FLAME_PARSER_H
#define FLAME_PARSER_H

enum NodeType {
    NODE_TYPE_MAX,
};

typedef struct Node {
    char*  value;
    struct Node* nodes;
    size_t size;
} Node;

enum ErrorType {
    ERROR_TYPE_OK,
    ERROR_TYPE_UNEXPECTED_SYMBOL,
    ERROR_TYPE_MAX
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