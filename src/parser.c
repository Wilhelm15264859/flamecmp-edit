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
        } oneof;
    };
    i32 slot;
    enum NodeType nodetype;
};

struct ParseRule {
    i32 slotcount;
    i32 length;
    const struct RuleUnit* units;
};
enum Rule {
    RULE_STMTS,
    RULE_FUNCTION,
    RULE_FUNCTION_ARG,
    RULE_MAX,
};

struct State {
    Token* tokens;
    usize length;
    usize cursor;
};

static const char* rulenames[RULE_MAX] = {
    [RULE_STMTS] = "STMTS",
    [RULE_FUNCTION] = "FUNCTION",
    [RULE_FUNCTION_ARG] = "FUNCTION_ARG",
}; 
static const struct ParseRule rules[RULE_MAX] = {
    [RULE_STMTS] = {1, 1, (struct RuleUnit[1]) {
        { RULE_TYPE_CHAIN, .chain = {(enum TokenType) -1, -1, RULE_FUNCTION}, .slot = INLINE_SLOT }
    }},
    [RULE_FUNCTION] = {2, 6, (struct RuleUnit[6]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = KEYWORD_TYPE_FUNCTION}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .optional = false, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_OPEN}, .slot = NO_SLOT},
        {RULE_TYPE_CHAIN, .chain = {TOKEN_TYPE_DELIMITER, DELIMETER_TYPE_COMMA, .ruleidx = RULE_FUNCTION_ARG}, .optional = true, .slot = 1},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_CLOSE}, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_DELIMITER, .subtype = DELIMETER_TYPE_SEMICOLON}, .slot = NO_SLOT},
    }},
    [RULE_FUNCTION_ARG] = {2, 3, (struct RuleUnit[3]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_DELIMITER, .subtype = DELIMETER_TYPE_COLON}, .optional = false, .slot = NO_SLOT},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .slot = 1},
    }},
};

static int parse_token(struct State* state, struct RuleUnit unit, Node* outnode);
static int parse_chain(struct State* state, struct RuleUnit unit, usize ruleidx, Node* outnode);
static int parse_rule(struct State* state, usize ruleid, Node* node);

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
            printf("Realloc!!!\n");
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

static int parse_rule(struct State* state, usize ruleid, Node* node) {
    // printf("PARSE_RULE\n");
    int rc = OK;
    Token* currenttoken = state->tokens + state->cursor;
    const struct ParseRule* rule = rules + ruleid;
    const struct RuleUnit* units = rule->units;
    node->size = rule->slotcount;
    node->nodes = calloc(node->size, sizeof(Node));
    node->type = ruleid;
    Node* slot = NULL;
    for (int i = 0; i < rule->length && rc == OK; i++) {
        switch (units[i].type) {
        case RULE_TYPE_TOKEN:
            // printf("RULE_TYPE_TOKEN\n");
            if (units[i].slot >= 0) {
                slot = node->nodes + units[i].slot;
            } else slot = NULL;
            if (parse_token(state, units[i], slot) != 0 && units[i].optional == false) {
                rc = FAIL;
                // error("Unexpected token",
                //     currenttoken->linestart,
                //     currenttoken->line,
                //     currenttoken->column + currenttoken->length + 1,
                //     currenttoken->length + 1
                // );
            }
            break;
        case RULE_TYPE_CHAIN:
            // printf("RULE_TYPE_CHAIN\n");
            if (units[i].slot == INLINE_SLOT) {
                // Освобождаем пустой массив слотов, созданный в начале parse_rule
                free(node->nodes); 
                // Пишем элементы цепочки прямо в текущий узел (сохраняя его тип RULE_STMTS)
                usize parent_type = node->type;
                rc = parse_chain(state, units[i], units[i].chain.ruleidx, node);
                node->type = parent_type;
            } else {
                Node* slot = (units[i].slot >= 0) ? (node->nodes + units[i].slot) : NULL;
                rc = parse_chain(state, units[i], units[i].chain.ruleidx, slot);
;
            }
            rc = parse_chain(state, units[i], units[i].chain.ruleidx, slot);
            break;
        case RULE_TYPE_NODE:
            // printf("RULE_TYPE_NODE\n");
            if (units[i].slot >= 0) {
                slot = node->nodes + units[i].slot;
            } else slot = NULL;
            rc = parse_rule(state, units[i].rule.ruleidx, slot);
            break;
        }
    }
    return rc;
}

static void print_node(Node* node, int indent) {
    for (int i = 0; i < indent; i++) {
        printf("\t");
    }
    if (node == NULL) {
        printf("(VOID)\n");
        return;
    } else if (node->type > RULE_MAX) return;
    if (node->token) {
        printf("'%.*s' [%d]. ", node->token->length, node->token->tokenstart, node->token->length);
    }
    printf("[%s] NODE_TYPE: %d. SUB: %zu\n", rulenames[node->type], node->type, node->size);
    if (node->size > 0) {
        for (int i = 0; i < node->size; i++) {
            print_node(node->nodes + i, indent + 1);
        }
    }
}

void parse(Token* tokens, usize length, Node** out_node) {
    if (!out_node) error("No output procided", NULL, 0, 0, 0);
    // printf("PARSE ENTER\n");
    struct State state = {
        .tokens = tokens,
        .length = length,
        .cursor = 0,
    };
    Node* rootnode = calloc(1, sizeof(Node));
    int err = parse_rule(&state, 0, rootnode);
    if (err != OK) {
        const Token* token = state.tokens = state.cursor;
        error("Unexcpected token\n", token->linestart, token->line, token->length, token->length);
    }
    print_node(rootnode, 0);
    *out_node = rootnode;
}
