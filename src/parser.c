#include "flame/parser.h"
#include "flame/error.h"
#include <stdlib.h>
#include <stdio.h>

#define NO_SLOT (-1)
#define INLINE_SLOT (-2)

enum RuleType {
    RULE_TYPE_TOKEN,
    RULE_TYPE_NODE,
};
struct RuleUnit {
    enum RuleType type;
    union {
        struct {
            enum TokenType type;
            i32 subtype;
        } token;
        struct {
            i32 ruleidx;
        } rule;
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
    RULE_STMT,
    RULE_FUNCTION,
    RULE_MAX,
};
static const struct ParseRule rules[RULE_MAX] = {
    [RULE_STMT] = {1, 1, (struct RuleUnit[1]) {
        { RULE_TYPE_NODE, .rule = {RULE_FUNCTION}, .slot = 0 }}},
    [RULE_FUNCTION] = {1, 5, (struct RuleUnit[5]) {
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = KEYWORD_TYPE_FUNCTION}, .slot = -1},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_IDENTIFIER, .subtype = -1}, .slot = 0},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_OPEN}, .slot = -1},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_BRACKET, .subtype = BRACKET_TYPE_ROUND_CLOSE}, .slot = -1},
        {RULE_TYPE_TOKEN, .token = {.type = TOKEN_TYPE_DELIMITER, .subtype = DELIMETER_TYPE_SEMICOLON}, .slot = -1},
    }}
};

static void parse_token(Token** pcurrenttoken, struct RuleUnit unit, usize length, Node* outnode) {
    Token* currenttoken = *pcurrenttoken;
    if (currenttoken == NULL) error("Unexcepted end of file",
        currenttoken->linestart,
        currenttoken->line,
        currenttoken->column + currenttoken->length + 1,
        currenttoken->length + 1
    );
    if (
        unit.token.type != currenttoken->type ||
        unit.token.subtype != currenttoken->subtype
    ) error("Unexpected token", currenttoken->linestart, currenttoken->line, currenttoken->column + currenttoken->length + 1, currenttoken->length + 1);
    printf("%d.%d\n", currenttoken->type, currenttoken->subtype);
    if (outnode) {
        outnode->token = currenttoken;
        outnode->size = 0;
        outnode->type = unit.nodetype;        
    }
    (*pcurrenttoken)++;
}

static void parse_rule(Token** pcurrenttoken, usize length, usize ruleid, Node* node) {
    const struct ParseRule* rule = rules + ruleid;
    const struct RuleUnit* units = rule->units;
    node->size = rule->slotcount;
    node->nodes = calloc(node->size, sizeof(Node));
    node->type = ruleid;
    Node* slot = NULL;
    for (int i = 0; i < rule->length; i++) {
        switch (units[i].type) {
        case RULE_TYPE_TOKEN:
            if (units[i].slot >= 0) {
                slot = node->nodes + units[i].slot;
            } else slot = NULL;
            parse_token(pcurrenttoken, units[i], length, slot);
            break;
        case RULE_TYPE_NODE:
            if (units[i].slot >= 0) {
                slot = node->nodes + units[i].slot;
            } else slot = NULL;
            parse_rule(pcurrenttoken, length, units->rule.ruleidx, slot);
            break;
        }
    }
}

void parse(Token* tokens, usize length, Node** out_node) {
    Node* rootnode = calloc(1, sizeof(Node));
    parse_rule(&tokens, length, 0, rootnode);
}
