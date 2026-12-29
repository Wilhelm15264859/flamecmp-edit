#ifndef FLAME_LEXER_H
#define FLAME_LEXER_H

#include "flame/common.h"
#include <stddef.h>

#define TOKEN_SUBTYPE_ANY (-2)

enum TokenType {
	TOKEN_TYPE_NONE = -1,
	TOKEN_TYPE_NUMBER = 0,
	TOKEN_TYPE_IDENTIFIER,
	TOKEN_TYPE_OPERATOR,
	TOKEN_TYPE_DELIMITER,
	TOKEN_TYPE_BRACKET,
	TOKEN_TYPE_STRING,
	TOKEN_TYPE_MAX,
};

enum KeywordType {
	KEYWORD_TYPE_NONE = -1,
	KEYWORD_TYPE_VAR, // var
	KEYWORD_TYPE_STRUCT, // struct
	KEYWORD_TYPE_UNION, // union
	KEYWORD_TYPE_PACKED, // packed
	KEYWORD_TYPE_PUBLIC, // public
	KEYWORD_TYPE_PRIVATE, // private
	KEYWORD_TYPE_IMPORT, // import
	KEYWORD_TYPE_INLINE, // inline
	KEYWORD_TYPE_NOINLINE, // noinline
	KEYWORD_TYPE_IF, // if
	KEYWORD_TYPE_ELSE, // else
	KEYWORD_TYPE_WHILE, // while
	KEYWORD_TYPE_FUNCTION, // fn
	KEYWORD_TYPE_COROUTINE, // co
	KEYWORD_TYPE_NAMESPACE, // namespace
	KEYWORD_TYPE_USING, // using
	KEYWORD_TYPE_TRY, // try
	KEYWORD_TYPE_CATCH, // catch
	KEYWORD_TYPE_MATCH, // match
	KEYWORD_TYPE_RETURN, // return
	KEYWORD_TYPE_MAX,
};

enum NumberType {
	NUMBER_TYPE_DECIMAL = 0, 		// 123
	NUMBER_TYPE_HEXODECIMAL,	// 0x145
	NUMBER_TYPE_BINARY,				// 010010b
	NUMBER_TYPE_OTHER,				// 12#3541
	NUMBER_TYPE_FLOAT,				// 12.2412
	NUMBER_TYPE_MAX,
};

enum OperatorType {
	// MATH
	OPERATOR_TYPE_ADD,			// + 
	OPERATOR_TYPE_SUBSTRACT,		// -
	OPERATOR_TYPE_MULTIPLY,			// *
	OPERATOR_TYPE_DEVIDE,			// /
	OPERATOR_TYPE_DWR,			// % // Devide with remainder, % in C
	OPERATOR_TYPE_INC,			// ++
	OPERATOR_TYPE_DEC,			// --
	OPERATOR_TYPE_ADD_EQUAL,		// +=
	OPERATOR_TYPE_SUBSTRACT_EQUAL,		// -=
	OPERATOR_TYPE_MULTIPLY_EQUAL,		// *=
	OPERATOR_TYPE_DEVIDE_EQUAL,		// /=
	OPERATOR_TYPE_DWR_EQUAL,		// %= // Devide with remainder, % in C
	// LOGICS
	OPERATOR_TYPE_LESS,			// <
	OPERATOR_TYPE_MORE,			// >
	OPERATOR_TYPE_EQUAL,			// =
	OPERATOR_TYPE_LOGIC_OR,			// ||
	OPERATOR_TYPE_LOGIC_NOT,		// !
	OPERATOR_TYPE_LESS_EQUAL,		// <=
	OPERATOR_TYPE_MORE_EQUAL,		// >=
	OPERATOR_TYPE_EQUAL_EQUAL,		// ==
	OPERATOR_TYPE_LOGIC_AND,		// &&
	OPERATOR_TYPE_NOT_EQUAL,		// !=
	// BITWISE
	OPERATOR_TYPE_BITWISE_XOR,		// ^
	OPERATOR_TYPE_BITWISE_NOT,		// ~
	OPERATOR_TYPE_BITWISE_SHIFTL,		// <<
	OPERATOR_TYPE_BITWISE_SHIFTR,		// >>
	OPERATOR_TYPE_BITWISE_OR,		// |
	OPERATOR_TYPE_BITWISE_AND,		// &
	OPERATOR_TYPE_BITWISE_XOR_EQUAL,	// ^=
	OPERATOR_TYPE_BITWISE_SHIFTL_EQUAL,	// <<=
	OPERATOR_TYPE_BITWISE_SHIFTR_EQUAL,	// >>=
	OPERATOR_TYPE_BITWISE_OR_EQUAL,		// |=
	OPERATOR_TYPE_BITWISE_AND_EQUAL,	// &=

	OPERATOR_TYPE_DEREF,			// '
	OPERATOR_TYPE_ARROW, 			// ->
	OPERATOR_TYPE_BOLD_ARROW, 		// =>
	OPERATOR_TYPE_MAX,
};

enum BracketType {
	BRACKET_TYPE_ROUND_OPEN, // (
	BRACKET_TYPE_ROUND_CLOSE, // )
	BRACKET_TYPE_SQUARE_OPEN, // [
	BRACKET_TYPE_SQUARE_CLOSE, // ]
	BRACKET_TYPE_CURVY_OPEN, // {
	BRACKET_TYPE_CURVY_CLOSE, // }
	BRACKET_TYPE_MAX,
};

enum DelimeterType {
	DELIMETER_TYPE_COMMA, // ','
	DELIMETER_TYPE_SEMICOLON, // ';'
	DELIMETER_TYPE_COLON, // :
	DELIMETER_TYPE_COLON_COLON, // ::
	DELIMETER_TYPE_DOT, // .
	DELIMETER_TYPE_DOT_DOT, // ..
	DELIMETER_TYPE_MAX,
};

typedef struct {
	unsigned int line, column;
	const char *linestart, *tokenstart;
	usize length;
	enum TokenType type;
	union {
		enum OperatorType operator;
		enum NumberType number;
		enum BracketType bracket;
		enum DelimeterType delimeter;
		enum KeywordType keyword;
		int subtype;
	};
} Token;

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

enum KeywordType getKeyword ( const char* word, usize length);
const char* token_type_name(const Token* t);
void tokenize(const char* code, usize codelength, Token** ptokens, usize* length);

#ifdef __cplusplus
}
#endif /* __cplusplus */


#endif /* FLAME_LEXER_H */