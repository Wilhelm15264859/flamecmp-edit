#ifndef FLAME_ANALYZER_H
#define FLAME_ANALYZER_H

#include "flame/lexer.h"
#include "flame/utils.h"

//Forward declarations
typedef struct Type Type;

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
    OPERATION_ADD,
    OPERATION_ADD_EQUALS,
    OPERATION_SUB_EQUALS,
    OPERATION_SHL_EQUALS,
    OPERATION_SHR_EQUALS,
    OPERATION_AND_EQUALS,
    OPERATION_OR_EQUALS,
    OPERATION_XOR_EQUALS,
    OPERATION_MUL_EQUALS,
    OPERATION_DIV_EQUALS,
    OPERATION_MOD_EQUALS,
    OPERATION_MOV,
    OPERATION_LOR,
    OPERATION_LAND,
    OPERATION_OR,
    OPERATION_XOR,
    OPERATION_AND,
    OPERATION_NOT_EQUALS,
    OPERATION_EQUALS,
    OPERATION_LESS,
    OPERATION_GREATER,
    OPERATION_ELESS,
    OPERATION_EGREATER,
    OPERATION_SUB,
    OPERATION_SHL,
    OPERATION_SHR,
    OPERATION_MUL,
    OPERATION_DIV,
    OPERATION_MOD,

    OPERATION_UNARY_GET_ADDRESS,
    OPERATION_UNARY_PRE_INC,
    OPERATION_UNARY_PRE_DEC,
    OPERATION_UNARY_CALL,
    OPERATION_UNARY_GET_FIELD,
    OPERATION_UNARY_GET_ELEMENT,
    OPERATION_UNARY_DEREFERENCE,

    OPERATION_VALUE_STRING,
    OPERATION_VALUE_NUMBER,
    OPERATION_VALUE_LOGIC
};

typedef struct Context {
    UnorderedMap types; //std::unordered_map<char*, Type*>
} Context;

typedef struct Expression {
    union {
        struct Expression* op1;
        const char* string;
        const char* number;
        bool logic;
    };
    enum Operation operation;
    union {
        struct Expression* op2;
        Vector args; //std::vector<Expression*>
        const char* name;
    };

    Type* type;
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

typedef struct BufferType {
    bool is_num;
    union {
        Expression* size;
        usize num_size;
    };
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
        enum PrimitiveType primitive;   // PRIMITIVE
        struct Type* source_type;       // POINTER_LIKE
        StructType struct_type;         // STRUCT
        BufferType buffer;              // BUFFER
        Vector tuple;                   // TUPLE     //std::vector<Type*>
        FnType fn_type;                 // FN_TYPE
    };
} Type;

typedef struct VarDecl {
    const char* name;
    Type* type;
    Expression* init;
} VarDecl;

typedef struct Instruction Instruction;

typedef struct Function {
    Vector parameters;
    Type* returns;
    Instruction* body;

    bool is_public, is_inline;
} Function;

enum InstructionKind {
    INSTRUCTION_KIND_VAR_DECL,
    INSTRUCTION_KIND_FUNCTION,
    INSTRUCTION_KIND_EXPRESSION
};

typedef struct Instruction {
    enum InstructionKind kind;
    union {
        VarDecl var_decl;
        Function function;
        Expression expr;
    };
} Instruction;

extern Token* current_token;

#endif /*FLAME_ANALYZER_H*/