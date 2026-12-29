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
        struct {
            i32 ruleidx;
        } rule;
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
    enum NodeType nodetype;
};

struct ParseRule {
    enum NodeType type;
    i32 slotcount;
    i32 length;
    const struct RuleUnit* units;
};
enum Rule {
    RULE_STMTS,
    RULE_STMT,
    RULE_FUNCTION,
    RULE_FUNCTION_PARAM,
    RULE_TYPED_IDENT,
    RULE_TYPE,
    RULE_ASSIGN,
    RULE_MAX,
};

struct State {
    Token* tokens;
    usize length;
    usize cursor;
};

static const char* rulenames[RULE_MAX] = {
    [RULE_STMTS] = "STMTS",
    [RULE_STMT] = "STMT",
    [RULE_FUNCTION] = "FUNCTION",
    [RULE_FUNCTION_PARAM] = "FUNCTION_PARAM",
    [RULE_TYPED_IDENT] = "TYPED_IDENT", 
    [RULE_TYPE] = "TYPE", 
    [RULE_ASSIGN] = "ASSIGN", 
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
    [NODE_TYPE_DEREFERENCE] = "DEREFERENCE",
    [NODE_TYPE_GET_ELEMENT] = "GET_ELEMENT",
    [NODE_TYPE_GET_FIELD] = "GET_FIELD",
    [NODE_TYPE_CALL] = "CALL",
    [NODE_TYPE_STRING_LITERAL] = "STRING_LITERAL",
    [NODE_TYPE_NUMBER_LITERAL] = "NUMBER_LITERAL",
    [NODE_TYPE_TYPE_NAME] = "TYPE_NAME",
};

static const struct ParseRule rules[RULE_MAX] = {
    [RULE_STMTS] = {NODE_TYPE_PROGRAM, 1, 1, (struct RuleUnit[1]) {
        { RULE_TYPE_CHAIN, .chain = {(enum TokenType) -1, -1, RULE_FUNCTION}, .slot = INLINE_SLOT }
    }},
    [RULE_STMT] = {NODE_TYPE_NODE, 1, 1, (struct RuleUnit[1]) {{ RULE_TYPE_FIRSTOF, .firstof = {.rule_count = 1, .rules = (struct RuleUnit[1]) {
        { RULE_TYPE_NODE, .rule = { RULE_FUNCTION }, .slot = 0}
    }}, .slot = 0 }}},
    [RULE_FUNCTION] = {NODE_TYPE_FUNCTION, 2, 6, (struct RuleUnit[6]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = KEYWORD_TYPE_FUNCTION}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .optional = false, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {        TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, .ruleidx = RULE_FUNCTION_PARAM}, .optional = true, .slot = 1},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_DELIMITER, .subtype = DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
    }},
    [RULE_FUNCTION_PARAM] = {NODE_TYPE_FN_PARAMETER, 2, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_NODE, .rule = {RULE_TYPED_IDENT}, .slot = 0},
        {RULE_TYPE_NODE, .rule = {RULE_ASSIGN}, .optional = true, .slot = 1},
    }},
    [RULE_ASSIGN] = {-1, 1, 2, (struct RuleUnit[2]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_OPERATOR, .subtype = OPERATOR_TYPE_EQUAL}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_NUMBER, .subtype = NUMBER_TYPE_DECIMAL}, .slot = 0}
    }},
    [RULE_TYPED_IDENT] = {-1, 2, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_DELIMITER, .subtype = DELIMETER_TYPE_COLON}, .optional = false, .slot = NO_SLOT},
        {RULE_TYPE_NODE, .rule = {RULE_TYPE}, .slot = 1},
    }},
    [RULE_TYPE] = {NODE_TYPE_TYPE, 1, 1, (struct RuleUnit[1]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .slot = 0},
    }}
    
};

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
        unit.token.subtype != currenttoken->subtype
    ) status = FAIL;
    
    if (outnode) {
        if (status == FAIL) {
            outnode->token = currenttoken;
            outnode->size = 0;
            outnode->type = -1;        
        } else {
            outnode->token = currenttoken;
            outnode->size = 0;
            outnode->type = unit.nodetype;        
        }
    }
    if (status == OK) {
        state->cursor++;
    }
    return status;
}
static int parse_chain(struct State* state, struct RuleUnit unit, usize ruleidx, Node* outnode) {
    if (state->cursor > state->length) error("Unexcepted end of file", NULL, 0, 0, 0);
    
    Token* currenttoken = state->tokens + state->cursor;
    Node* nodes = calloc(4, sizeof(Node));
    Node* nodeoff = nodes; // 0
    size_t capacity = 4; // += 4, when reached

    int rc = parse_rule(state, unit.chain.ruleidx, nodeoff);
    // printf("[0] CHAIN_ELEM: %*s\n", (int) currenttoken->length, currenttoken->tokenstart);
    nodeoff++;
    if (rc == FAIL) {
        free(nodes);
        if (outnode) {
            outnode->size = 0;
            outnode->nodes = NULL;
            outnode->type = ruleidx;
        }
        return OK;
    }
    while ((state->cursor < state->length) && (unit.chain.separator_type == -1 && unit.chain.separator_subtype == -1) || (
        parse_token(state,
            (struct RuleUnit) {
                .type = RULE_TYPE_TOKEN,
                .token = {.type = unit.chain.separator_type, unit.chain.separator_subtype},
                .optional = false
            },
            NULL
        ) == OK
    )) {
        size_t off = nodeoff - nodes;
        // printf("[%zu] CHAIN_ELEM: %*s\n", off, (int) currenttoken->length, currenttoken->tokenstart);
        if (off % 4 == 0 && nodeoff != nodes) {
            capacity += 4;
            nodes = realloc(nodes, capacity * sizeof(struct Node));
            nodeoff = nodes + off;
        }
        parse_rule(state, unit.chain.ruleidx, nodeoff);
        nodeoff++;
    }
    if (outnode) {
        outnode->size = nodeoff - nodes;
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
        if (unit->slot >= 0) {
            slot = outnode->nodes + unit->slot;
        } else slot = NULL;
        if (parse_token(state, *unit, slot) != 0 && unit->optional == false) {
            rc = FAIL;
        }
        break;
    case RULE_TYPE_FIRSTOF:
        if (unit->slot == INLINE_SLOT) {
            free(outnode->nodes); 
            usize parent_type = outnode->type;
            rc = parse_firstof(state, *unit, outnode);
            outnode->type = parent_type;
        } else {
            Node* slot = (unit->slot >= 0) ? (outnode->nodes + unit->slot) : NULL;
            rc = parse_firstof(state, *unit, slot);
        }
        break;
    case RULE_TYPE_CHAIN:
        if (unit->slot == INLINE_SLOT) {
            free(outnode->nodes); 
            usize parent_type = outnode->type;
            rc = parse_chain(state, *unit, unit->chain.ruleidx, outnode);
            outnode->type = parent_type;
        } else {
            Node* slot = (unit->slot >= 0) ? (outnode->nodes + unit->slot) : NULL;
            rc = parse_chain(state, *unit, unit->chain.ruleidx, slot);
        }
        break;
    case RULE_TYPE_NODE:
        if (unit->slot >= 0) {
            slot = outnode->nodes + unit->slot;
        } else slot = NULL;
        rc = parse_rule(state, unit->rule.ruleidx, slot);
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
    // printf("PARSE_RULE\n");
    int rc = OK;
    Token* currenttoken = state->tokens + state->cursor;
    const struct ParseRule* rule = rules + ruleid;
    const struct RuleUnit* units = rule->units;
    node->size = rule->slotcount;
    node->nodes = calloc(node->size, sizeof(Node));
    node->type = rule->type;
    for (int i = 0; i < rule->length && rc == OK; i++) {
        rc = parse_rule_unit(state, units + i, node);
    }
    return rc;
}

static void print_node(Node* node, int indent) {
    if (node == NULL) {
        return;
    } 
    if (node->type == (enum NodeType)-1 && node->token == NULL && node->size == 0) {
        printf("%*.s(EMPTY)\n", indent * 4, "");
        return;
    }
    printf("%*.s", indent * 4, "");
    if (node->token) {
        printf("'%.*s' [%ld]. ", (int) node->token->length, node->token->tokenstart, node->token->length);
    }
    printf("[%s] SUB CNT: %zu\n", node->type == -1 ? "NULL" : nodenames[node->type], node->size);
    if (node->size > 0) {
        for (int i = 0; i < node->size; i++) {
            print_node(node->nodes + i, indent + 1);
        }
    }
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
    if (err != OK) {
        const Token* token = state.tokens + state.cursor;
        error("Unexcpected token\n", token->linestart, token->line, token->length, token->length);
    }
    print_node(rootnode, 0);
    *out_node = rootnode;
}
