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


#endif /* FLAME_PARSER_H */