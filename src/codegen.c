#include "flame/lexer.h"
#include "flame/type.h"

#include "flame/codegen.h"

Vector scopes;

static Node* getNode(Node* node, usize index) {
    return node->nodes[index];
}

void codegen(Node* program) {
    scopes = vectorNew();
    Scope* global_scope = pushScope();

    Type* premitive = malloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i1;
    unorderedMapInstert(global_scope->types, "i1", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i8;
    unorderedMapInstert(global_scope->types, "i8", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i16;
    unorderedMapInstert(global_scope->types, "i16", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i32;
    unorderedMapInstert(global_scope->types, "i32", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i64;
    unorderedMapInstert(global_scope->types, "i64", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_i128;
    unorderedMapInstert(global_scope->types, "i128", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_ssize;
    unorderedMapInstert(global_scope->types, "ssize", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u1;
    unorderedMapInstert(global_scope->types, "u1", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u8;
    unorderedMapInstert(global_scope->types, "u8", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u16;
    unorderedMapInstert(global_scope->types, "u16", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u32;
    unorderedMapInstert(global_scope->types, "u32", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u64;
    unorderedMapInstert(global_scope->types, "u64", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_u128;
    unorderedMapInstert(global_scope->types, "u128", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_usize;
    unorderedMapInstert(global_scope->types, "usize", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_f16;
    unorderedMapInstert(global_scope->types, "f16", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_bf16;
    unorderedMapInstert(global_scope->types, "bf16", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_f32;
    unorderedMapInstert(global_scope->types, "f32", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_f64;
    unorderedMapInstert(global_scope->types, "f64", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_f128;
    unorderedMapInstert(global_scope->types, "u128", premitive);

    premitive = flmalloc(sizeof(Type));
    premitive->kind = TYPE_KIND_PREMITIVE;
    premitive->data.premitive = PT_fsize;
    unorderedMapInstert(global_scope->types, "fsize", premitive);

    popScope();
}

void popScope() {
    Vector back = vectorBack(scopes);

    usize i = 0;
    usize size = vectorSize(back);
    while (i < size) {
        free(vectorGet(back, i));
    }

    vectorPopBack(scopes);
}
void* flmalloc(usize size) {
    void* memory = malloc(size);
    Scope* scope = vectorBack(scopes);
    vectorPushBack(scope->pointers, memory);

    return memory;
}
Scope* pushScope() {
    Scope* scope = malloc(sizeof(Scope));
    vectorPushBack(scopes, scope);
    return scope;
}