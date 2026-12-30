#include "flame/parser.h"
#include "flame/error.h"
#include <stdlib.h>
#include <stdio.h>

#define NO_SLOT (-1)
#define INLINE_SLOT (-2)

enum RuleType {
    RULE_TYPE_TOKEN,
    RULE_TYPE_CHAIN,
    RULE_TYPE_FIRSTOF,
    RULE_TYPE_NODE,
};

struct RuleUnit {
    enum RuleType type;
    bool optional:1;
    union {
        struct {
            enum TokenType type;
            i32 subtype;
        } token;
        i32 rule;
        struct {
            // -1 -1 X to X X X X, where X can be a = 2; or b = 3; or c = (5 - 2);
            // a b X for X a-b X a-b X
            enum TokenType separator_type;
            i32 separator_subtype;
            i32 ruleidx;
        } chain;
        struct {
            usize rule_count;
            struct RuleUnit* rules;
        } firstof;
    };
    i32 slot;
};

struct ParseRule {
    i32 slotcount;
    i32 length;
    const struct RuleUnit* units;
};

struct State {
    Token* tokens;
    usize length;
    usize cursor;
    usize max_cursor;
};

static const char* nodenames[NODE_TYPE_MAX] = {
    [NODE_TYPE_PROGRAM] = "PROGRAM",
    [NODE_TYPE_NODE] = "NODE",
    [NODE_TYPE_DECL_INSTR] = "DECL_INSTR",
    [NODE_TYPE_EXEC_INSTR] = "EXEC_INSTR",
    [NODE_TYPE_OPTIONAL_TYPE] = "OPTIONAL_TYPE",
    [NODE_TYPE_OPTIONAL_INIT] = "OPTIONAL_INIT",
    [NODE_TYPE_NAMED_TYPE] = "NAMED_TYPE",
    [NODE_TYPE_OPTIONAL_NAMED_TYPE] = "OPTIONAL_NAMED_TYPE",
    [NODE_TYPE_STRUCT] = "STRUCT",
    [NODE_TYPE_IS_PACKED] = "IS_PACKED",
    [NODE_TYPE_STRUCT_FIELD] = "STRUCT_FIELD",
    [NODE_TYPE_ACCESS] = "ACCESS",
    [NODE_TYPE_IDENTIFIER] = "IDENTIFIER",
    [NODE_TYPE_NAME] = "NAME",
    [NODE_TYPE_UNION] = "UNION",
    [NODE_TYPE_UNION_BODY] = "UNION_BODY",
    [NODE_TYPE_VAR_DECL] = "VAR_DECL",
    [NODE_TYPE_STMT_VAR_DECL] = "STMT_VAR_DECL",
    [NODE_TYPE_TYPE] = "TYPE",
    [NODE_TYPE_BUFFER_TYPE] = "BUFFER_TYPE",
    [NODE_TYPE_POINTER] = "POINTER",
    [NODE_TYPE_REFERENCE] = "REFERENCE",
    [NODE_TYPE_STRUCT_TYPE] = "STRUCT_TYPE",
    [NODE_TYPE_TUPLE] = "TUPLE",
    [NODE_TYPE_FN_TYPE] = "FN_TYPE",
    [NODE_TYPE_MATCH] = "MATCH",
    [NODE_TYPE_VALUE_MATCH] = "VALUE_MATCH",
    [NODE_TYPE_VALUE_MATCH_BODY] = "VALUE_MATCH_BODY",
    [NODE_TYPE_VALUE_PATTERN_MATCH] = "VALUE_PATTERN_MATCH",
    [NODE_TYPE_UNION_MATCH] = "UNION_MATCH",
    [NODE_TYPE_UNION_MATCH_BODY] = "UNION_MATCH_BODY",
    [NODE_TYPE_UNION_PATTERN_MATCH] = "UNION_PATTERN_MATCH",
    [NODE_TYPE_USING] = "USING",
    [NODE_TYPE_FUNCTION] = "FUNCTION",
    [NODE_TYPE_COROUTINE] = "COROUTINE",
    [NODE_TYPE_FN_RET] = "FN_RET",
    [NODE_TYPE_FN_PARAMETERS] = "FN_PARAMETERS",
    [NODE_TYPE_FN_PARAMETER] = "FN_PARAMETER",
    [NODE_TYPE_RETURN] = "RETURN",
    [NODE_TYPE_INLINING] = "INLINING",
    [NODE_TYPE_IF] = "IF",
    [NODE_TYPE_ELSE] = "ELSE",
    [NODE_TYPE_WHILE] = "WHILE",
    [NODE_TYPE_CONDITION] = "CONDITION",
    [NODE_TYPE_BRACE_SCOPE] = "BRACE_SCOPE",
    [NODE_TYPE_PAREN_SCOPE] = "PAREN_SCOPE",
    [NODE_TYPE_TRY] = "TRY",
    [NODE_TYPE_CATCH] = "CATCH",
    [NODE_TYPE_EXPRESSION] = "EXPRESSION",
    [NODE_TYPE_STMT_EXPRESSION] = "STMT_EXPRESSION",
    [NODE_TYPE_EXPR_STEP1] = "EXPR_STEP1",
    [NODE_TYPE_EXPR_STEP2] = "EXPR_STEP2",
    [NODE_TYPE_EXPR_STEP3] = "EXPR_STEP3",
    [NODE_TYPE_EXPR_STEP4] = "EXPR_STEP4",
    [NODE_TYPE_EXPR_STEP5] = "EXPR_STEP5",
    [NODE_TYPE_EXPR_STEP6] = "EXPR_STEP6",
    [NODE_TYPE_EXPR_STEP7] = "EXPR_STEP7",
    [NODE_TYPE_EXPR_STEP8] = "EXPR_STEP8",
    [NODE_TYPE_EXPR_STEP9] = "EXPR_STEP9",
    [NODE_TYPE_EXPR_STEP10] = "EXPR_STEP10",
    [NODE_TYPE_EXPR_STEP11] = "EXPR_STEP11",
    [NODE_TYPE_EXPR_ADD_EQUALS] = "EXPR_ADD_EQUALS",
    [NODE_TYPE_EXPR_SUB_EQUALS] = "EXPR_SUB_EQUALS",
    [NODE_TYPE_EXPR_SHL_EQUALS] = "EXPR_SHL_EQUALS",
    [NODE_TYPE_EXPR_SHR_EQUALS] = "EXPR_SHR_EQUALS",
    [NODE_TYPE_EXPR_AND_EQUALS] = "EXPR_AND_EQUALS",
    [NODE_TYPE_EXPR_OR_EQUALS] = "EXPR_OR_EQUALS",
    [NODE_TYPE_EXPR_XOR_EQUALS] = "EXPR_XOR_EQUALS",
    [NODE_TYPE_EXPR_MUL_EQUALS] = "EXPR_MUL_EQUALS",
    [NODE_TYPE_EXPR_DIV_EQUALS] = "EXPR_DIV_EQUALS",
    [NODE_TYPE_EXPR_MOD_EQUALS] = "EXPR_MOD_EQUALS",
    [NODE_TYPE_EXPR_MOV] = "EXPR_MOV",
    [NODE_TYPE_EXPR_LOR] = "EXPR_LOR",
    [NODE_TYPE_EXPR_LAND] = "EXPR_LAND",
    [NODE_TYPE_EXPR_OR] = "EXPR_OR",
    [NODE_TYPE_EXPR_XOR] = "EXPR_XOR",
    [NODE_TYPE_EXPR_AND] = "EXPR_AND",
    [NODE_TYPE_EXPR_EQUALS] = "EXPR_EQUALS",
    [NODE_TYPE_EXPR_NOT_EQUALS] = "EXPR_NOT_EQUALS",
    [NODE_TYPE_EXPR_LESS] = "EXPR_LESS",
    [NODE_TYPE_EXPR_GREATER] = "EXPR_GREATER",
    [NODE_TYPE_EXPR_ELESS] = "EXPR_ELESS",
    [NODE_TYPE_EXPR_EGREATER] = "EXPR_EGREATER",
    [NODE_TYPE_EXPR_SHL] = "EXPR_SHL",
    [NODE_TYPE_EXPR_SHR] = "EXPR_SHR",
    [NODE_TYPE_EXPR_ADD] = "EXPR_ADD",
    [NODE_TYPE_EXPR_SUB] = "EXPR_SUB",
    [NODE_TYPE_EXPR_MUL] = "EXPR_MUL",
    [NODE_TYPE_EXPR_DIV] = "EXPR_DIV",
    [NODE_TYPE_EXPR_MOD] = "EXPR_MOD",
    [NODE_TYPE_OPERAND] = "OPERAND",
    [NODE_TYPE_GET_ADDRESS] = "GET_ADDRESS",
    [NODE_TYPE_PRE_INC] = "PRE_INC",
    [NODE_TYPE_PRE_DEC] = "PRE_DEC",
    [NODE_TYPE_POSTFIX_UNARY] = "POSTFIX_UNARY",
    [NODE_TYPE_VALUE_SUFFIX] = "VALUE_SUFFIX",
    [NODE_TYPE_DEREFERENCE] = "DEREFERENCE",
    [NODE_TYPE_GET_ELEMENT] = "GET_ELEMENT",
    [NODE_TYPE_GET_FIELD] = "GET_FIELD",
    [NODE_TYPE_CALL] = "CALL",
    [NODE_TYPE_VALUE] = "VALUE",
    [NODE_TYPE_PAREN_EXPR] = "PAREN_EXPR",
    [NODE_TYPE_STRING_LITERAL] = "STRING_LITERAL",
    [NODE_TYPE_NUMBER_LITERAL] = "NUMBER_LITERAL",
    [NODE_TYPE_RAW] = "RAW",
    [NODE_TYPE_TYPE_NAME] = "TYPE_NAME",
};

static const struct ParseRule rules[NODE_TYPE_MAX] = {
    [NODE_TYPE_PROGRAM] = {0, 1, (struct RuleUnit[1]) {
        { RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_NODE}, .slot = INLINE_SLOT }
    }},
    [NODE_TYPE_NODE] = {0, 1, (struct RuleUnit[1]) {{ RULE_TYPE_FIRSTOF, .firstof = {.rule_count = 2, .rules = (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_DECL_INSTR, .slot = INLINE_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = INLINE_SLOT },
    }}, .slot = 0 }}},
    [NODE_TYPE_DECL_INSTR] = {0, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .firstof = {5, (struct RuleUnit[5]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_STRUCT, .slot = INLINE_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_UNION, .slot = INLINE_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_USING, .slot = INLINE_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_FUNCTION, .slot = INLINE_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_COROUTINE, .slot = INLINE_SLOT },
    }}}}},
    [NODE_TYPE_EXEC_INSTR] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .firstof = {9, (struct RuleUnit[9]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_STMT_VAR_DECL, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IF, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_WHILE, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_BRACE_SCOPE, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_PAREN_SCOPE, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TRY, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_MATCH, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_STMT_EXPRESSION, .slot = 0 },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_RETURN, .slot = 0 },
    }}}}},
    [NODE_TYPE_OPTIONAL_TYPE] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COLON}, .optional = true, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .optional = true, .slot = 0},
    }},
    [NODE_TYPE_OPTIONAL_INIT] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_EQUAL}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 0},
    }},
    [NODE_TYPE_NAMED_TYPE] = {2, 3, (struct RuleUnit[3]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 0},
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COLON}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 1},
    }},
    [NODE_TYPE_OPTIONAL_NAMED_TYPE] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_NAMED_TYPE, .slot = 0},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 0},
    }}}}},
    [NODE_TYPE_STRUCT] = {4, 5, (struct RuleUnit[5]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_STRUCT}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_ACCESS, .optional = true, .slot = 0},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IS_PACKED, .optional = true, .slot = 1},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 2},
        { RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
            { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_STRUCT_TYPE, .slot = 3 }
        }}, .slot = 3},
    }},
    [NODE_TYPE_IS_PACKED] = {1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_PACKED}, .slot = INLINE_SLOT}
    }},
    [NODE_TYPE_INLINING] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_INLINE}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_NOINLINE}, .slot = 0},        
    }}}}},
    [NODE_TYPE_STRUCT_FIELD] = {2, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPTIONAL_NAMED_TYPE, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPTIONAL_INIT, .optional = true, .slot = 1},
    }},
    [NODE_TYPE_ACCESS] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .slot = 0, .firstof = {2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_PUBLIC}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_PRIVATE}, .slot = 0},
    }}}}},
    [NODE_TYPE_IDENTIFIER] = {0, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COLON_COLON, .ruleidx = NODE_TYPE_NAME}, .slot = INLINE_SLOT},
    }},
    [NODE_TYPE_NAME] = {0, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, -1}, .slot = INLINE_SLOT},
    }},
    [NODE_TYPE_UNION] = {3, 4, (struct RuleUnit[4]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_UNION}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_ACCESS, .optional = true, .slot = 0},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 1},
        { RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
            { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_UNION_BODY, .slot = 2 }
        }}, .slot = 2},
    }},
    [NODE_TYPE_UNION_BODY] = {0, 3, (struct RuleUnit[3]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_OPEN}, .slot = NO_SLOT},
        { RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_OPTIONAL_NAMED_TYPE}, .slot = INLINE_SLOT},
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_VAR_DECL] = {3, 5, (struct RuleUnit[6]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_VAR}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 0},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_OPTIONAL_TYPE, .slot = 1},
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_EQUAL}, .slot = NO_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 2},
    }},
    [NODE_TYPE_STMT_VAR_DECL] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_VAR_DECL, .slot = 0},
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_TYPE] = {0, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .firstof = {7, (struct RuleUnit[7]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_BUFFER_TYPE, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_POINTER, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_REFERENCE, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_STRUCT_TYPE, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TUPLE, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_FN_TYPE, .slot = INLINE_SLOT},
        { RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE_NAME, .slot = INLINE_SLOT},
    }}, .slot = 0}}},
    [NODE_TYPE_BUFFER_TYPE] = {2, 4, (struct RuleUnit[4]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_SQUARE_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .optional = true, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_SQUARE_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 1,},
    }},
    [NODE_TYPE_POINTER] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEREF}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 0},
    }},
    [NODE_TYPE_REFERENCE] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_AND}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 0},
    }},
    [NODE_TYPE_STRUCT_TYPE] = {0, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_STRUCT_FIELD}, .slot = INLINE_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_TUPLE] = {0, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_TYPE}, .optional = true, .slot = INLINE_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_FN_TYPE] = {2, 5, (struct RuleUnit[5]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_FUNCTION}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_TYPE}, .optional = true, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_FN_RET, .optional = true, .slot = 1},
    }},
    [NODE_TYPE_MATCH] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_MATCH}, .optional = false, .slot = NO_SLOT},
        {RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
            {RULE_TYPE_NODE, .rule = NODE_TYPE_VALUE_MATCH, .slot = 0},
            {RULE_TYPE_NODE, .rule = NODE_TYPE_UNION_MATCH, .slot = 0}
        }}, .slot = 0},
    }},
    [NODE_TYPE_VALUE_MATCH] = {2, 4, (struct RuleUnit[4]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_VALUE_MATCH_BODY, .slot = 1},
    }},
    [NODE_TYPE_VALUE_MATCH_BODY] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_VALUE_PATTERN_MATCH}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_VALUE_PATTERN_MATCH] = {2, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BOLD_ARROW}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 1},
    }},
    [NODE_TYPE_UNION_MATCH] = {2, 4, (struct RuleUnit[4]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_SQUARE_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_SQUARE_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_UNION_MATCH_BODY, .slot = 1},
    }},
    [NODE_TYPE_UNION_MATCH_BODY] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_UNION_PATTERN_MATCH}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_UNION_PATTERN_MATCH] = {2, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BOLD_ARROW}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 1},
    }},
    [NODE_TYPE_USING] = {2, 4, (struct RuleUnit[4]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_USING}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_NAMESPACE}, .optional = true, .slot = 0},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_IDENTIFIER}, .optional = false, .slot = 1},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_FUNCTION] = {6, 9, (struct RuleUnit[9]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_FUNCTION}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_ACCESS, .optional = true, .slot = 0,},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_INLINING, .optional = true, .slot = 1},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 2},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_FN_PARAMETERS, .optional = true, .slot = 3},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_FN_RET, .optional = true, .slot = 4},
        {RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
            {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
            {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 5},
        }}, .slot = 5}
    }},
    [NODE_TYPE_COROUTINE] = {5, 8, (struct RuleUnit[8]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_COROUTINE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_ACCESS, .optional = true, .slot = 0,},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 1},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_FN_PARAMETERS, .optional = true, .slot = 2},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_FN_RET, .optional = true, .slot = 3},
        {RULE_TYPE_FIRSTOF, .firstof = {2, (struct RuleUnit[2]) {
            {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
            {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 4},
        }}, .slot = 4}
    }},
    [NODE_TYPE_FN_RET] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_ARROW}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE, .slot = 0,},
    }},
    [NODE_TYPE_FN_PARAMETERS] = {0, 1, (struct RuleUnit[]) {
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_FN_PARAMETER}, .slot = INLINE_SLOT},
    }},
    [NODE_TYPE_FN_PARAMETER] = {2, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPTIONAL_NAMED_TYPE, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPTIONAL_INIT, .optional = true, .slot = 1},
    }},
    [NODE_TYPE_RETURN] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_RETURN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_STMT_EXPRESSION, .slot = 0},
    }},
    [NODE_TYPE_IF] = {3, 4, (struct RuleUnit[4]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_IF}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_CONDITION, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 1},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_ELSE, .optional = true, .slot = 2},
    }},
    [NODE_TYPE_ELSE] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_ELSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 0},
    }},
    [NODE_TYPE_WHILE] = {2, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_WHILE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_CONDITION, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 1},
    }},
    [NODE_TYPE_CONDITION] = {0, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .slot = 0, .firstof = {2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = INLINE_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_VAR_DECL, .slot = INLINE_SLOT},
    }}}}},
    [NODE_TYPE_BRACE_SCOPE] = {0, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_NODE}, .optional = true, .slot = INLINE_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_CURVY_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_PAREN_SCOPE] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_NODE}, .optional = true, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_TRY] = {2, 3, (struct RuleUnit[3]){
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_TRY}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXEC_INSTR, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_CATCH, .slot = 1,},
    }},
    [NODE_TYPE_CATCH] = {2, 5, (struct RuleUnit[5]){
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_IDENTIFIER, KEYWORD_TYPE_CATCH}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_UNION_MATCH_BODY, .slot = 1},
    }},
    [NODE_TYPE_STMT_EXPRESSION] = {0, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = INLINE_SLOT},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_EXPRESSION] = {1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0},
    }},
    [NODE_TYPE_EXPR_STEP1] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP2, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {11, (struct RuleUnit[11]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_ADD_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SUB_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SHL_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SHR_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_AND_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_OR_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_XOR_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_MUL_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_DIV_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_MOD_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_MOV, .slot = 1 },
        }}, .slot = 1 }
    }},
    [NODE_TYPE_EXPR_ADD_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_ADD_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_SUB_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_SUBSTRACT_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_SHL_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_SHIFTL_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_SHR_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_SHIFTR_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_AND_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_AND_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_OR_EQUALS] = {1, 2, (struct RuleUnit[3]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_OR_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_XOR_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_XOR_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_MUL_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_MULTIPLY_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_DIV_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEVIDE_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_MOD_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DWR_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_MOV] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP1, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP2] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP3, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {1, (struct RuleUnit[1]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_LOR, .slot = 1 },
        }}, .slot = 1 }
    }},
    [NODE_TYPE_EXPR_LOR] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_LOGIC_OR}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP2, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP3] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP4, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {1, (struct RuleUnit[1]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_LAND, .slot = 1 },
        }}, .slot = 1 }
    }},
    [NODE_TYPE_EXPR_LAND] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_LOGIC_AND}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP3, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP4] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP5, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {1, (struct RuleUnit[1]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_OR, .slot = 1 },
        }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_OR] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_OR}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP4, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP5] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP6, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {1, (struct RuleUnit[1]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_XOR, .slot = 1 },
        }}, .slot = 1 }
    }},
    [NODE_TYPE_EXPR_XOR] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_XOR}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP5, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP6] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP7, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {1, (struct RuleUnit[1]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_AND, .slot = 1 },
    }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_AND] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_AND}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP6, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP7] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP8, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {2, (struct RuleUnit[2]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_EQUALS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_NOT_EQUALS, .slot = 1 },
    }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_EQUAL_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP7, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_NOT_EQUALS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_NOT_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP7, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP8] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP9, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {4, (struct RuleUnit[4]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_LESS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_GREATER, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_ELESS, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_EGREATER, .slot = 1 },
        }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_LESS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_LESS}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP8, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_GREATER] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_MORE}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP8, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_ELESS] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_LESS_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP8, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_EGREATER] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_MORE_EQUAL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP8, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP9] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP10, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {2, (struct RuleUnit[2]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SHL, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SHR, .slot = 1 },
        }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_SHL] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_SHIFTL}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP9, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_SHR] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_SHIFTR}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP9, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP10] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP11, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {2, (struct RuleUnit[2]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_ADD, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_SUB, .slot = 1 },
        }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_ADD] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_ADD}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP10, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_SUB] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_SUBSTRACT}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP10, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_STEP11] = {2, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_NODE, .rule = NODE_TYPE_OPERAND, .slot = 0 },
        { RULE_TYPE_FIRSTOF, .optional = true, .firstof = {3, (struct RuleUnit[3]) {
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_MUL, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_DIV, .slot = 1 },
            { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_MOD, .slot = 1 },
        }}, .slot = 1 }}},
    [NODE_TYPE_EXPR_MUL] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_MULTIPLY}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP11, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_DIV] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEVIDE}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP11, .slot = 0 },
    }},
    [NODE_TYPE_EXPR_MOD] = {1, 2, (struct RuleUnit[2]) {
        { RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DWR}, .slot = NO_SLOT },
        { RULE_TYPE_NODE, .rule = NODE_TYPE_EXPR_STEP11, .slot = 0 },
    }},
    [NODE_TYPE_OPERAND] = {0, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .slot = 0, .firstof = {4, (struct RuleUnit[4]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_GET_ADDRESS, .slot = INLINE_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_PRE_INC, .slot = INLINE_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_PRE_DEC, .slot = INLINE_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_POSTFIX_UNARY, .slot = INLINE_SLOT},
    }}}}},
    [NODE_TYPE_GET_ADDRESS] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_BITWISE_AND}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPERAND, .slot = 0},
    }},
    [NODE_TYPE_PRE_INC] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_INC}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPERAND, .slot = 0},
    }},
    [NODE_TYPE_PRE_DEC] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEC}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_OPERAND, .slot = 0},
    }},
    [NODE_TYPE_POSTFIX_UNARY] = {2, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_VALUE, .slot = 0},
        {RULE_TYPE_CHAIN, .optional = true, .chain = {TOKEN_TYPE_NONE, -1, NODE_TYPE_VALUE_SUFFIX}, .slot = 1}
    }},
    [NODE_TYPE_VALUE_SUFFIX] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .slot = 0, .firstof = {4, (struct RuleUnit[4]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_DEREFERENCE, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_GET_ELEMENT, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_GET_FIELD, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_CALL, .slot = 0},
    }}}}},
    [NODE_TYPE_DEREFERENCE] = {0, 1, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_OPERATOR, OPERATOR_TYPE_DEREF}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_GET_ELEMENT] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET,BRACKET_TYPE_SQUARE_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_EXPRESSION}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET,BRACKET_TYPE_SQUARE_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_GET_FIELD] = {1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_DOT}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 0},
    }},
    [NODE_TYPE_CALL] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, NODE_TYPE_EXPRESSION}, .optional = true, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_VALUE] = {1, 1, (struct RuleUnit[1]) {{RULE_TYPE_FIRSTOF, .slot = 0, .firstof = {4, (struct RuleUnit[4]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_STRING_LITERAL, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_NUMBER_LITERAL, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_TYPE_NAME, .slot = 0},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_PAREN_EXPR, .slot = 0},
    }}}}},
    [NODE_TYPE_PAREN_EXPR] = {1, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = NODE_TYPE_EXPRESSION, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_BRACKET, BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
    }},
    [NODE_TYPE_STRING_LITERAL] = {1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_STRING, -1,}, .slot = INLINE_SLOT},
    }},
    [NODE_TYPE_NUMBER_LITERAL] = {1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_TOKEN, .token = {TOKEN_TYPE_NUMBER, TOKEN_SUBTYPE_ANY,}, .slot = INLINE_SLOT},
    }},
    [NODE_TYPE_TYPE_NAME] = {1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_NODE, .rule = NODE_TYPE_IDENTIFIER, .slot = 0},
    }}
};

static void free_node_contents(Node* node);

static int parse_token(struct State* state, struct RuleUnit unit, Node* outnode);
static int parse_firstof(struct State* state, struct RuleUnit unit, Node* outnode);
static int parse_chain(struct State* state, struct RuleUnit unit, usize ruleidx, Node* outnode);
static int parse_rule(struct State* state, usize ruleid, Node* node);

static int parse_rule_unit(struct State* state, const struct RuleUnit* unit, Node* outnode);

static int parse_token(struct State* state, struct RuleUnit unit, Node* outnode) {

    if (state->cursor >= state->length) return FAIL;
    Token* currenttoken = state->tokens + state->cursor;
    int status = OK;
    if (
        unit.token.type != currenttoken->type ||
        (unit.token.subtype != TOKEN_SUBTYPE_ANY && unit.token.subtype != currenttoken->subtype)
    ) status = FAIL;
    
    if (outnode) {
        if (status == FAIL) {
            outnode->token = NULL;
            outnode->size = 0;
            outnode->type = -1;        
        } else {
            outnode->token = currenttoken;
            outnode->size = 0;
            if (unit.slot != INLINE_SLOT) {
                outnode->type = NODE_TYPE_RAW;        
            }
        }
    }
    if (status == OK) {
        state->cursor++;
        if (state->cursor > state->max_cursor) {
            state->max_cursor = state->cursor;
        }
    }
    return status;
}
static int parse_chain(struct State* state, struct RuleUnit unit, usize ruleidx, Node* outnode) {
    if (state->cursor > state->length) error("Unexcepted end of file", NULL, 0, 0, 0);
    
    Token* currenttoken = state->tokens + state->cursor;
    size_t capacity = 4;
    size_t count = 0;
    Node* nodes = calloc(capacity, sizeof(Node));
    
    usize prev_cursor = state->cursor;
    int rc = parse_rule(state, unit.chain.ruleidx, nodes + count);
    if (rc == FAIL) {
        free(nodes);
        if (outnode) {
            outnode->size = 0;
            outnode->nodes = NULL;
            outnode->type = -1;
        }
        return unit.optional ? OK : FAIL;
    }
    count++;

    bool no_sep = (unit.chain.separator_type == TOKEN_TYPE_NONE && unit.chain.separator_subtype == -1);

    struct RuleUnit sep_unit = {
        .type = RULE_TYPE_TOKEN,
        .slot = NO_SLOT,
        .token = {.type = unit.chain.separator_type, .subtype = unit.chain.separator_subtype},
        .optional = false
    };

    while (state->cursor < state->length && (no_sep || parse_token(state, sep_unit, NULL) == OK)) {
        if (count >= capacity) {
            capacity += 4;
            nodes = realloc(nodes, capacity * sizeof(struct Node));
        }
        prev_cursor = state->cursor;
        if (parse_rule(state, unit.chain.ruleidx, nodes + count) == FAIL || state->cursor == prev_cursor) {
            if (no_sep) {
                break;
            }
            for (size_t i = 0; i < count; i++) {
                free_node_contents(&nodes[i]);
            }
            free(nodes);
            return FAIL;
        }
        count++;
    }
    if (outnode) {
        outnode->size = count;
        outnode->nodes = nodes;
        outnode->type = ruleidx;
    }
    return OK;
}
static int parse_firstof(struct State* state, struct RuleUnit unit, Node* outnode) {
    int rc = FAIL;
    usize rulecount = unit.firstof.rule_count;
    for (usize i = 0; i < rulecount && rc == FAIL; i++) {
        rc = parse_rule_unit(state, unit.firstof.rules + i, outnode);
        // parse_rule(state, unit.firstof.rules[i]);
    }
    return rc;
}
static int parse_rule_unit(struct State* state, const struct RuleUnit* unit, Node* outnode) {
    int rc = OK;
    Node* slot = NULL;
    switch (unit->type) {
    case RULE_TYPE_TOKEN:
        if (unit->slot == INLINE_SLOT) {
            if (outnode->nodes) {
                free(outnode->nodes);
                outnode->nodes = NULL;
                outnode->size = 0;
            }
            usize parent_type = outnode->type;
            if (parse_token(state, *unit, outnode) != OK && unit->optional == false) {
                rc = FAIL;
            }
            outnode->type = parent_type;
        } else {
            slot = (unit->slot >= 0 && outnode) ? (outnode->nodes + unit->slot) : NULL;
            if (parse_token(state, *unit, slot) != OK && unit->optional == false) {
                rc = FAIL;
            }
        }
        break;
    case RULE_TYPE_FIRSTOF:
        rc = parse_firstof(state, *unit, outnode);
        if (rc == FAIL && unit->optional) {
            rc = OK;
            if (unit->slot >= 0 && outnode && outnode->nodes) {
                outnode->nodes[unit->slot].type = -1;
                outnode->nodes[unit->slot].size = 0;
            }
        }
        break;
    case RULE_TYPE_CHAIN:
        if (unit->slot == INLINE_SLOT) {
            free(outnode->nodes); 
            outnode->nodes = NULL;
            outnode->size = 0;
            usize parent_type = outnode->type;
            rc = parse_chain(state, *unit, unit->chain.ruleidx, outnode);
            outnode->type = parent_type;
        } else {
            slot = (unit->slot >= 0 && outnode) ? (outnode->nodes + unit->slot) : NULL;
            rc = parse_chain(state, *unit, unit->chain.ruleidx, slot);
        }
        break;
    case RULE_TYPE_NODE:
        if (unit->slot == INLINE_SLOT) {
            free(outnode->nodes); 
            outnode->nodes = NULL;
            outnode->size = 0;
            rc = parse_rule(state, unit->rule, outnode);
        } else {
            slot = (unit->slot >= 0 && outnode) ? (outnode->nodes + unit->slot) : NULL;
            rc = parse_rule(state, unit->rule, slot);
        }
        if (rc == FAIL && unit->optional) {
            rc = OK;
            if (slot) {
                slot->type = -1;
                slot->size = 0;
            }
        }
        break;
    }
    return rc;
}
static int parse_rule(struct State* state, usize ruleid, Node* node) {
    Token* currenttoken = state->tokens + state->cursor;
    const struct ParseRule* rule = rules + ruleid;
    if (rule->length == 0 || rule->units == NULL) {
        return FAIL;
    }
    usize saved_cursor = state->cursor;
    int rc = OK;
    const struct RuleUnit* units = rule->units;

    if (node) {
        node->size = rule->slotcount;
        node->nodes = (node->size > 0) ? calloc(node->size, sizeof(Node)) : NULL;
        node->type = ruleid;
        node->token = NULL;
    }
    
    for (int i = 0; i < rule->length && rc == OK; i++) {
        rc = parse_rule_unit(state, units + i, node);
    }
    if (rc == FAIL) {
        free_node_contents(node);
        state->cursor = saved_cursor;
    }
    return rc;
}

static int get_left_assoc_prec(enum NodeType type) {
    switch (type) {
        case NODE_TYPE_EXPR_LOR:
            return 2;
        case NODE_TYPE_EXPR_LAND:
            return 3;
        case NODE_TYPE_EXPR_OR:
            return 4;
        case NODE_TYPE_EXPR_XOR:
            return 5;
        case NODE_TYPE_EXPR_AND:
            return 6;
        case NODE_TYPE_EXPR_EQUALS:
        case NODE_TYPE_EXPR_NOT_EQUALS:
            return 7;
        case NODE_TYPE_EXPR_LESS:
        case NODE_TYPE_EXPR_GREATER:
        case NODE_TYPE_EXPR_ELESS:
        case NODE_TYPE_EXPR_EGREATER:
            return 8;
        case NODE_TYPE_EXPR_SHL:
        case NODE_TYPE_EXPR_SHR:
            return 9;
        case NODE_TYPE_EXPR_ADD:
        case NODE_TYPE_EXPR_SUB:
            return 10;
        case NODE_TYPE_EXPR_MUL:
        case NODE_TYPE_EXPR_DIV:
        case NODE_TYPE_EXPR_MOD:
            return 11;
        default:
            return 0;
    }
}

static bool is_transparent_wrapper(enum NodeType type) {
    switch (type) {
        case NODE_TYPE_EXPRESSION:
        case NODE_TYPE_STMT_EXPRESSION:
        case NODE_TYPE_STMT_VAR_DECL:
        case NODE_TYPE_VALUE:
        case NODE_TYPE_OPERAND:
        case NODE_TYPE_PAREN_EXPR:
        case NODE_TYPE_CONDITION:
        case NODE_TYPE_EXEC_INSTR:
        case NODE_TYPE_DECL_INSTR:
        case NODE_TYPE_TYPE:
        case NODE_TYPE_OPTIONAL_NAMED_TYPE:
            return true;
        default:
            return false;
    }
}

static void flatten_and_rotate(Node* node) {
    if (!node || !node->nodes || node->size == 0) return;

    for (size_t i = 0; i < node->size; i++) {
        flatten_and_rotate(&node->nodes[i]);
    }
    if (is_transparent_wrapper(node->type) && node->size == 1) {
        Node child = node->nodes[0];
        free(node->nodes);
        *node = child;
        return;
    }

    if (node->type == NODE_TYPE_POSTFIX_UNARY && node->size == 2) {
        Node current = node->nodes[0];
        Node suffixes = node->nodes[1];

        if (suffixes.type == (enum NodeType)-1 && suffixes.size == 0) {
            free(node->nodes);
            *node = current;
            return;
        }

        for (size_t i = 0; i < suffixes.size; i++) {
            Node wrapper = suffixes.nodes[i];
            Node op = (wrapper.type == NODE_TYPE_VALUE_SUFFIX && wrapper.size == 1)
                      ? wrapper.nodes[0]
                      : wrapper;
            if (wrapper.type == NODE_TYPE_VALUE_SUFFIX && wrapper.size == 1) {
                free(wrapper.nodes);
            }

            if (op.type == NODE_TYPE_DEREFERENCE) {
                op.size = 1;
                op.nodes = calloc(1, sizeof(Node));
                op.nodes[0] = current;
            } else {
                Node arg = op.nodes[0];
                op.size = 2;
                op.nodes = realloc(op.nodes, 2 * sizeof(Node));
                op.nodes[0] = current;
                op.nodes[1] = arg;
            }
            current = op;
        }
        if (suffixes.nodes) {
            free(suffixes.nodes);
        }

        free(node->nodes);
        *node = current;
        return;
    }

    if (node->type >= NODE_TYPE_EXPR_STEP1 && node->type <= NODE_TYPE_EXPR_STEP11 && node->size == 2) {
        Node left = node->nodes[0];
        Node tail = node->nodes[1];

        if (tail.type == (enum NodeType)-1 && tail.size == 0) {
            free(node->nodes);
            *node = left;
            return;
        }
        if (tail.size == 1) {
            Node right = tail.nodes[0];
            free(tail.nodes);
            node->type = tail.type;
            node->nodes[0] = left;
            node->nodes[1] = right;
        }
    }

    int prec = get_left_assoc_prec(node->type);
    if (prec > 0 && node->size == 2) {
        while (node->nodes[1].size == 2 && get_left_assoc_prec(node->nodes[1].type) == prec) {
            Node right = node->nodes[1];
            Node* new_left = calloc(1, sizeof(Node));
            *new_left = *node;
            new_left->nodes = calloc(2, sizeof(Node));
            new_left->nodes[0] = node->nodes[0];
            new_left->nodes[1] = right.nodes[0];

            free(node->nodes);
            *node = right;
            node->nodes[0] = *new_left;
            free(new_left);

            flatten_and_rotate(&node->nodes[0]);
        }
    }
}

static void free_node_contents(Node* node) {
    if (!node) return;
    if (node->nodes) {
        for (size_t i = 0; i < node->size; i++) {
            free_node_contents(&node->nodes[i]);
        }
        free(node->nodes);
        node->nodes = NULL;
    }
    node->size = 0;
}

static void print_node(Node* node, int indent) {
    if (node == NULL) {
        return;
    }
    printf("%*s{ ", indent * 4, "");
    if (node->type == (enum NodeType)-1 && node->token == NULL && node->size == 0) {
        printf("void }");
        return;
    }
    if (node->token) {
        printf(".text ='%.*s' ", (int) node->token->length, node->token->tokenstart);
    }
    printf(".type = '%s', ", node->type == -1 ? "NULL" : nodenames[node->type]);
    if (node->size > 0) {
        printf(" .size = %zu, .nodes = (struct Node[]) {\n", node->size);
        for (int i = 0; i < node->size; i++) {
            print_node(node->nodes + i, indent + 1);
            printf(",\n");
        }
        printf("%*s}, ", indent * 4, "");
    }
    printf("}");
    // printf("%*.s", indent * 4, "");
}

void parse(Token* tokens, usize length, Node** out_node) {
    if (!out_node) error("No output procided", NULL, 0, 0, 0);
    struct State state = {
        .tokens = tokens,
        .length = length,
        .cursor = 0,
    };
    Node* rootnode = calloc(1, sizeof(Node));
    int err = parse_rule(&state, 0, rootnode);
    if (err != OK || state.cursor < state.length) {
        const Token* token = state.tokens + state.max_cursor;
        error("Unexpected token\n", token->linestart, token->line, token->column, token->length);
    }
    flatten_and_rotate(rootnode);
#ifdef DEBUG
    printf("rootnode = ");
    print_node(rootnode, 0);
    printf(";\n");
#endif
    *out_node = rootnode;
}
