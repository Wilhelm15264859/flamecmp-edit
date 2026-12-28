#ifndef FLAME_CODEGEN_H
#define FLAME_CODEGEN_H

#include "flame/parser.h"
#include "flame/utils.h"

typedef struct Scope {
    UnorderedMap types;  //<char*, Type*>

    Vector pointers; //<Vector<void*>>
} Scope;

extern Vector scopes;

void codegen(Node* program);
void popScope();
void* flmalloc(usize size);

#endif /* FLAME_CODEGEN_H */