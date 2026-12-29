/*!
 * @file common.h
 * @brief Common types and data
*/
#ifndef FLAME_COMMON_H
#define FLAME_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>

typedef enum {
    FAIL = -1,
    OK = 0,
    LEXER_FAIL = -2,
    PARSER_FAIL = -4,
} status_t;

typedef ssize_t isize;
typedef size_t usize;

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef uint8_t uchar, u8;
typedef uint16_t ushort, u16;
typedef uint32_t uint, u32;
typedef uint64_t ulong, u64;

#endif /* FLAME_COMMON_H */