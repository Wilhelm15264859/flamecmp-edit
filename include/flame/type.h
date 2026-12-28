#ifndef FLAME_TYPE_H
#define FLAME_TYPE_H

enum TypeKind {
    TYPE_KIND_PREMITIVE = 0
};

enum PremitiveType {
    PT_i1 = 0, PT_i8, PT_i16, PT_i32, PT_i64, PT_i128, PT_ssize,
    PT_u1, PT_u8, PT_u16, PT_u32, PT_u64, PT_u128, PT_usize,
    PT_f16, PT_bf16, PT_f32, PT_f64, PT_f128, PT_fsize,
    PT_void
};

union TypeData {
    enum PremitiveType premitive;
};

typedef struct Type {
    enum  TypeKind kind;
    union TypeData data;
} Type;

void initPremitiveTypes();

#endif /*FLAME_TYPE_H*/