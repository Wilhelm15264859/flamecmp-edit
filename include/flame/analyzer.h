#ifndef FLAME_ANALYZER_H
#define FLAME_ANALYZER_H

#include "flame/lexer.h"
#include "flame/utils.h"

enum PrimitiveType {
    PT_i1 = 0,
    PT_i8,
    PT_i16,
    PT_i32,
    PT_i64,
    PT_i128,
    PT_ssize,
    PT_u1,
    PT_u8,
    PT_u16,
    PT_u32,
    PT_u64,
    PT_u128,
    PT_usize,
    PT_f16,
    PT_bf16,
    PT_f32,
    PT_f64,
    PT_f128,
    PT_fsize,
    PT_void,
    PT_MAX,
    PT_SIGNED_MIN = PT_i1,
    PT_SIGNED_MAX = PT_ssize,
    PT_UNSIGNED_MIN = PT_u1,
    PT_UNSIGNED_MAX = PT_usize,
    PT_FLOAT_MIN = PT_f16,
    PT_FLOAT_MAX = PT_fsize,
};

enum Operation {
    OPERATION_ADD
};

typedef struct Expression {
    struct Expression* op1;
    enum Operation operation;
    struct Expression* op2;
} Expression;

enum TypeKind {
    TYPE_KIND_PRIMITIVE,
    TYPE_KIND_REFERENCE,
    TYPE_KIND_POINTER,
    TYPE_KIND_STRUCT,
    TYPE_KIND_BUFFER,
    TYPE_KIND_TUPLE,
    TYPE_KIND_FN_TYPE
};

typedef struct Type Type;

typedef struct BufferType {
    Expression* size;
    Type* source_type;
} BufferType;

typedef struct StructType {
    UnorderedMap names;               //std::unordered_map<const char*, usize> - выдаст индекс
    Vector types;                     //std::vector<Type*>
    UnorderedMapUsize default_values; //std::unordered_map<usize, Expression*> - принимает индекс, выдаёт инициализацию
} StructType;

typedef struct FnType {
    Vector parameters; //std::vector<Parameter*>
    Type*  ret;
} FnType;

typedef struct Type {
    enum TypeKind kind;
    union {
        enum PrimitiveType primitive;
        struct Type* source_type;
        StructType* struct_type;
        BufferType* buffer;
        Vector tuple; //std::vector<Type*>
        FnType* type;
    };
} Type;

typedef struct VarDecl {
    const char* name;
    Type* type;
    Expression* init;
} VarDecl;

enum InstructionKind {
    INSTRUCTION_KIND_VAR_DECL
};

typedef struct Instruction {
    enum InstructionKind kind;
    union {
        VarDecl var_decl;
    };
} Instruction;

extern Vector scopes; //std::vector<Scope*>
extern Token* current_token;

#endif /*FLAME_ANALYZER_H*/