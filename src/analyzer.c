#include <stdlib.h>

#include "flame/common.h"
#include "flame/parser.h"
#include "flame/utils.h"
#include "flame/error.h"

#include "flame/analyzer.h"

Vector scopes; //std::vector<Scope*>
Token* current_token;

static struct {
    Type type;
    const char* name;
} primitives[] = {
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i1, .name = "i1"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i8, .name = "i8"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i16, .name = "i16"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i32, .name = "i32"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i64, .name = "i64"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_i128, .name = "i128"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u1, .name = "u1"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u8, .name = "u8"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u16, .name = "u16"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u32, .name = "u32"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u64, .name = "u64"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_u128, .name = "u128"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_f16, .name = "f16"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_bf16, .name = "bf16"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_f32, .name = "f32"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_f64, .name = "f64"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_f128, .name = "f128"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_usize, .name = "usize"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_ssize, .name = "ssize"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_fsize, .name = "fsize"},
    {.type.kind = TYPE_KIND_PRIMITIVE, .type.primitive = PT_void, .name = "void"}
};

static Node* getNode(Node* node, usize index) {
    return node->nodes + index;
}

Type* voidType() {
    Type* t = malloc(sizeof(Type));
    t->kind = TYPE_KIND_PRIMITIVE;
    t->primitive = PT_void;
    return t;
}

//Forward declarations:
Type* analyzeType(Node* node);

void unexpectedNode(Node* node) {
    char buffer[256];
    sprintf(buffer, "Unexpected node with type '%d'", node->type);
    error(
        buffer,
        node->token->linestart,
        node->token->line,
        node->token->column,
        node->token->length
    );
}

void expectNode(Node* node, enum NodeType type) {
    current_token = node->token;
    if (node->type != type) {
        unexpectedNode(node);
    }
}

const char* getIdentifier(Node* node) {
    expectNode(node, NODE_TYPE_IDENTIFIER);

    return node->token->tokenstart;
}

Expression* analyzeOptionalInit(Node* node) {
    expectNode(node, NODE_TYPE_OPTIONAL_INIT);

    Node* child = getNode(node, 0);

    if (child->type == -1)
        return NULL;
    else if (child->type == NODE_TYPE_EXPRESSION)
        return analyzeExpression(child);
    else
        unexpectedNode(node);
}

Type* analyzeNamedType(Node* node, const char** out_name) {
    expectNode(node, NODE_TYPE_NAMED_TYPE);

    const char* str = getIdentifier(getNode(node, 0));
    Type* ret = analyzeType(getNode(node, 1));

    if (out_name) *out_name = str;
    return ret;
}

Type* analyzeOptionalNamedType(Node* node, const char** out_name) {
    expectNode(node, NODE_TYPE_OPTIONAL_NAMED_TYPE);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_NAMED_TYPE) {
        const char* name;
        Type* type = analyzeNamedType(child, &name);
        
        if (out_name) *out_name = name;
        return type;
    }
    else if (child->type == NODE_TYPE_TYPE) {
        if (out_name) *out_name = NULL;
        return analyzeType(child);
    }
    else
        unexpectedNode(child);
}

Type* analyzeField(Node* node, const char** out_name, Expression** out_init) {
    expectNode(node, NODE_TYPE_STRUCT_FIELD);

    const char* name;
    Type* type = analyzeOptionalNamedType(getNode(node, 0), &name);
    Expression* init = analyzeOptionalInit(getNode(node, 1));

    if (out_name) *out_name = name;
    if (out_init) *out_init = init;

    return type;
}

Type* analyzeStructType(Node* node) {
    expectNode(node, NODE_TYPE_STRUCT_TYPE);

    StructType* str = malloc(sizeof(StructType));

    usize i = 0;
    while (i < node->size) {
        const char* name;
        Expression* init;

        Node* field = getNode(node, i);
        Type* type = analyzeField(field, &name, &init);

        vectorPushBack(str->types, type);
        if (name) unorderedMapInsert(str->names, name, (void*)i);
        if (init) unorderedMapUsizeInsert(str->default_values, i, init);
    }

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_STRUCT;
    ret->struct_type = str;

    return ret;
}

Type* analyzePointer(Node* node) {
    expectNode(node, NODE_TYPE_REFERENCE);

    Type* type = analyzeType(getNode(node, 0));
    if (type->kind == TYPE_KIND_PRIMITIVE && type->primitive == PT_void)
        return type;

    if (type->kind == TYPE_KIND_TUPLE) {
        usize i = 0;
        while (i < vectorSize(type->tuple)) {
            Type* new_type = malloc(sizeof(Type));
            new_type->kind = TYPE_KIND_POINTER;
            new_type->source_type = *vectorGet(type->tuple, i);
            *vectorGet(type->tuple, i) = new_type;
        }
        return type;
    }

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_POINTER;
    ret->source_type = type;

    return ret;
}

Type* analyzeReference(Node* node) {
    expectNode(node, NODE_TYPE_REFERENCE);

    Type* type = analyzeType(getNode(node, 0));
    if (type->kind == TYPE_KIND_PRIMITIVE && type->primitive == PT_void)
        return type;

    if (type->kind == TYPE_KIND_TUPLE) {
        usize i = 0;
        while (i < vectorSize(type->tuple)) {
            Type* new_type = malloc(sizeof(Type));
            new_type->kind = TYPE_KIND_REFERENCE;
            new_type->source_type = *vectorGet(type->tuple, i);
            *vectorGet(type->tuple, i) = new_type;
        }
        return type;
    }

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_REFERENCE;
    ret->source_type = type;

    return ret;
}

Type* analyzeBufferType(Node* node) {
    expectNode(node, NODE_TYPE_BUFFER_TYPE);

    Node* expr = getNode(node, 0);
    Expression* size;

    if (expr->type == -1)
        size = analyzeExpression(expr);
    else
        size = NULL;

    Type* type = analyzeType(getNode(node, 1));

    if (type->kind == TYPE_KIND_PRIMITIVE && type->primitive == PT_void)
        return type;

    if (type->kind == TYPE_KIND_TUPLE) {
        usize i = 0;
        while (i < vectorSize(type->tuple)) {
            BufferType* buf = malloc(sizeof(BufferType));
            buf->size = size;
            buf->source_type = *vectorGet(type->tuple, i);

            Type* new_type = malloc(sizeof(Type));
            new_type->kind = TYPE_KIND_BUFFER;
            new_type->buffer = buf;

            *vectorGet(type->tuple, i) = new_type;
        }
        return type;
    }

    BufferType* buf = malloc(sizeof(BufferType));
    buf->source_type = type;
    buf->size = size;

    Type* ret   = malloc(sizeof(Type));
    ret->kind   = TYPE_KIND_BUFFER;
    ret->buffer = buf;

    return ret;
}

Type* analyzeTuple(Node* node) {
    expectNode(node, NODE_TYPE_TUPLE);

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_TUPLE;
    ret->tuple = vectorNew();

    usize i = 0;
    while (i < node->size) {
        vectorPushBack(ret->tuple, analyzeType(getNode(node, i)));
        i++;
    }

    return ret;
}

Type* analyzeFnType(Node* node) {
    expectNode(node, NODE_TYPE_FN_TYPE);
}

Type* analyzeType(Node* node) {
    expectNode(node, NODE_TYPE_TYPE);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_REFERENCE)
        return analyzeReference(child);
    else if (child->type == NODE_TYPE_POINTER)
        return analyzePointer(child);
    else if (child->type == NODE_TYPE_BUFFER_TYPE)
        return analyzeBufferType(child);
    else if (child->type == NODE_TYPE_STRUCT_TYPE)
        return analyzeStructType(child);
    else if (child->type == NODE_TYPE_TUPLE)
        return analyzeTuple(child);
    else if (child->type == NODE_TYPE_FN_TYPE)
        return analyzeFnType(child);
    else if (child->type == NODE_TYPE_TYPE_NAME)
        return analyzeTypeName(child);
    else
        unexpectedNode(node);
}

Type* anlyzeOptionalType(Node* node) {
    expectNode(node, NODE_TYPE_OPTIONAL_TYPE);

    Node* child = getNode(node, 0);

    if (child->type == -1)
        return voidType();
    else if (child->type == NODE_TYPE_TYPE)
        return analyzeType(child);
    else
        unexpectedNode(child);
}

Instruction* analyzeVarDecl(Node* node) {
    expectNode(node, NODE_TYPE_VAR_DECL);

    Instruction* ret = malloc(sizeof(Instruction));
    ret->kind = INSTRUCTION_KIND_VAR_DECL;

    ret->var_decl.name = getIdentifier(getNode(node, 0));
    ret->var_decl.type = anlyzeOptionalType(getNode(node, 1));
    ret->var_decl.init = analyzeExpression(getNode(node, 2));

    return ret;
}

Instruction* analyzeExecInstr(Node* node) {
    expectNode(node, NODE_TYPE_EXEC_INSTR);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_VAR_DECL)
        return analyzeVarDecl(child);
    else if (child->type == NODE_TYPE_IF)
        return analyzeIf(child);
    else if (child->type == NODE_TYPE_WHILE)
        return analyzeWhile(child);
}

Instruction* analyzeDeclInstr(Node* node) {
    expectNode(node, NODE_TYPE_DECL_INSTR);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_STRUCT)
        return analyzeStruct(child);
    else if (child->type == NODE_TYPE_UNION)
        return analyzeUnion(child);
    else if (child->type == NODE_TYPE_USING)
        return analyzeUsing();
    else if (child->type == NODE_TYPE_FUNCTION)
        return analyzeFunction();
    else if (child->type == NODE_TYPE_COROUTINE)
        return analyzeCoroutine();
}

Instruction* analyzeNode(Node* node) {
    expectNode(node, NODE_TYPE_NODE);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_DECL_INSTR)
        return analyzeDeclInstr(child);
    else if (child->type == NODE_TYPE_EXEC_INSTR)
        return analyzeExecInstr(child);
    else
        unexpectedNode(child);
}

//std::vector<Instruction*>
Vector analyzeProgram(Node* node) {
    expectNode(node, NODE_TYPE_PROGRAM);

    Vector instrs = vectorNew(); //std::vector<Instruction*>

    usize i = 0;
    while (i < node->size) {
        vectorPushBack(instrs, analyzeNode(getNode(node, i)));
    }
}

//std::vector<Instruction*>
Vector analyze(Node* node) {
    scopes = vectorNew();

    usize i = 0;
    while (i < 21) {
        addType(primitives[i].name, &primitives[i].type);
    }

    return analyzeProgram(node);
}