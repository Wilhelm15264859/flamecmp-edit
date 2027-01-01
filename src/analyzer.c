#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "flame/common.h"
#include "flame/lexer.h"
#include "flame/parser.h"
#include "flame/utils.h"
#include "flame/error.h"

#include "flame/analyzer.h"

Vector types;     //std::vector<std::unordered_map<char*, Type*>>
Vector variables; //std::vector<std::unordered_map<char*, Expression*>>

Token* current_token;

//Forward declarations:
Type* analyzeType(Node* node);
Expression* analyzeExprStep1(Node* node);
Expression* analyzeExprStep2(Node* node);
Expression* analyzeExprStep3(Node* node);
Expression* analyzeExprStep4(Node* node);
Expression* analyzeExprStep5(Node* node);
Expression* analyzeExprStep6(Node* node);
Expression* analyzeExprStep7(Node* node);
Expression* analyzeExprStep8(Node* node);
Expression* analyzeExprStep9(Node* node);
Expression* analyzeExprStep10(Node* node);
Expression* analyzeExprStep11(Node* node);
Expression* analyzeOperand(Node* node);
Expression* analyzePostfixUnary(Node* node);
Expression* analyzeExpression(Node* node);
Instruction* analyzeExecInstr(Node* node);
void toStrType(Type* type, char* buffer);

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

void newContext() {
    vectorPushBack(types, unorderedMapNew());
    vectorPushBack(variables, unorderedMapNew());
}

void addType(const char* name, Type* type) {
    usize i = 0;
    usize size = vectorSize(types);
    while (i < size) {
        UnorderedMap map = *vectorGet(types, i);
        Type* type = unorderedMapGet(map, name);

        if (type) {
            char buffer[256];
            sprintf(buffer, "Type '%s' already exists", name);
            error(
                buffer,
                current_token->linestart,
                current_token->line,
                current_token->column,
                current_token->length
            );
        }

        i++;
    }

    UnorderedMap map = vectorBack(types);
    unorderedMapInsert(map, name, type);
}

Type* getType(const char* name) {
    usize i = 0;
    usize size = vectorSize(types);
    while (i < size) {
        UnorderedMap map = *vectorGet(types, i);
        Type* type = unorderedMapGet(map, name);

        if (type)
            return type;

        i++;
    }

    char buffer[256];
    sprintf(buffer, "Unknown type '%s'", name);
    error(
        buffer,
        current_token->linestart,
        current_token->line,
        current_token->column,
        current_token->length
    );
}

Expression* getVariable(const char* name) {
    usize i = 0;
    usize size = vectorSize(types);
    while (i < size) {
        UnorderedMap map = *vectorGet(variables, i);
        Expression* expr = unorderedMapGet(map, name);

        if (expr)
            return expr;

        i++;
    }

    char buffer[256];
    sprintf(buffer, "Unknown variable '%s'", name);
    error(
        buffer,
        current_token->linestart,
        current_token->line,
        current_token->column,
        current_token->length
    );
}

static Node* getNode(Node* node, usize index) {
    return node->nodes + index;
}

Type* voidType() {
    Type* t = malloc(sizeof(Type));
    t->kind = TYPE_KIND_PRIMITIVE;
    t->primitive = PT_void;
    return t;
}

[[noreturn]] void unexpectedNode(Node* node) {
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

Type* getArray(usize size, Type* type) {
    Type* arr = malloc(sizeof(Type));
    arr->kind = TYPE_KIND_BUFFER;
    arr->buffer.source_type = type;
    arr->buffer.is_num = true;
    arr->buffer.num_size = size;

    return arr;
}

Vector argsToTypes(Vector args) { //std::vector<Expression*> -> std::vector<Type*>
    Vector types = vectorNew();

    usize i = 0;
    usize size = vectorSize(args);
    while (i < size) {
        Expression* expr = *vectorGet(args, i);
        vectorPushBack(types, expr->type);
    }

    return types;
}

[[noreturn]] void analyzerError(const char* msg) {
    error(
        msg,
        current_token->linestart,
        current_token->line,
        current_token->column,
        current_token->length
    );
}

// Operations
char* toStrTypes(const Vector vector) {
    /* To convert vector to a {',' a} */
    static char buffer[1024] = { 0 };
    if (vector == NULL) return buffer;
    usize length = vectorSize(vector);
    if (length > 0) {
        toStrType(*vectorGet(vector, 0), buffer);
        for (usize i = 1; i < length; i++) {
            strcat(buffer, ", ");
            toStrType(*vectorGet(vector, i), buffer);
        }
    }
    return buffer;
}

void toStrType(Type* type, char* buffer) {
    Type* ptr = type;
    while (true) {
        if (ptr->kind == TYPE_KIND_TUPLE) {
            strcat(buffer, "(");
            strcat(buffer, toStrTypes(ptr->tuple));
            strcat(buffer, ")");

            break;
        }
        else if (ptr->kind == TYPE_KIND_PRIMITIVE) {
            if      (ptr->primitive == PT_i1) strcat(buffer, "i1");
            else if (ptr->primitive == PT_i8) strcat(buffer, "i8");
            else if (ptr->primitive == PT_i16) strcat(buffer, "i16");
            else if (ptr->primitive == PT_i32) strcat(buffer, "i32");
            else if (ptr->primitive == PT_i64) strcat(buffer, "i64");
            else if (ptr->primitive == PT_i128) strcat(buffer, "i128");
            else if (ptr->primitive == PT_ssize) strcat(buffer, "ssize");
            else if (ptr->primitive == PT_u1) strcat(buffer, "u1");
            else if (ptr->primitive == PT_u8) strcat(buffer, "u8");
            else if (ptr->primitive == PT_u16) strcat(buffer, "u16");
            else if (ptr->primitive == PT_u32) strcat(buffer, "u32");
            else if (ptr->primitive == PT_u64) strcat(buffer, "u64");
            else if (ptr->primitive == PT_u128) strcat(buffer, "u128");
            else if (ptr->primitive == PT_usize) strcat(buffer, "usize");
            else if (ptr->primitive == PT_f16) strcat(buffer, "f16");
            else if (ptr->primitive == PT_bf16) strcat(buffer, "bf16");
            else if (ptr->primitive == PT_f32) strcat(buffer, "f32");
            else if (ptr->primitive == PT_f64) strcat(buffer, "f64");
            else if (ptr->primitive == PT_f128) strcat(buffer, "f128");
            else if (ptr->primitive == PT_fsize) strcat(buffer, "fsize");
            else if (ptr->primitive == PT_void) strcat(buffer, "void");
        }
        else if (ptr->kind == TYPE_KIND_REFERENCE) {
            strcat(buffer, "&");
            toStrType(ptr->source_type, buffer);
            
        }
        else if (ptr->kind == TYPE_KIND_POINTER) {
            strcat(buffer, "'");
            toStrType(ptr->source_type, buffer);
        }
        else if (ptr->kind == TYPE_KIND_STRUCT) {
            strcat(buffer, "{");
            strcat(buffer, toStrTypes(ptr->struct_type.types));
            strcat(buffer, "}");
        }
        else if (ptr->kind == TYPE_KIND_BUFFER) {
            strcat(buffer, "[");
            toStrType(ptr->buffer.source_type, buffer);
            strcat(buffer, "]");
        }
        else if (ptr->kind == TYPE_KIND_FN_TYPE) {
            strcat(buffer, "fn(");
            strcat(buffer, toStrTypes(ptr->fn_type.parameters));
            strcat(buffer, ")");
            toStrType(ptr->fn_type.ret, buffer);
        }
    }
}

Type* useCall(Type* type, Vector params) {
    if (type->kind != TYPE_KIND_FN_TYPE) {
        char buffer[1024];

        char type_str[1024];
        toStrType(type, type_str);

        sprintf(buffer, "Cannot do '(%s)(%s)'", type_str, toStrTypes(params));
        analyzerError(buffer);
    }

    compareParams(type->fn_type.parameters, params);

    return type->fn_type.ret;
}

// Analyze functions

bool analyzeAccess(Node* node) {
    if (node->type == -1)
        return false;

    expectNode(node, NODE_TYPE_ACCESS);

    if (node->token->keyword == KEYWORD_TYPE_PUBLIC)
        return true;
    else
        return false;
}

bool analyzeInlining(Node* node) {
    if (node->type == -1)
        return false;

    expectNode(node, NODE_TYPE_INLINING);

    if (node->token->keyword == KEYWORD_TYPE_INLINE)
        return true;
    else
        return false;
}

Type* analyzeFnRetType(Node* node) {
    expectNode(node, NODE_TYPE_FN_RET);

    return analyzeType(getNode(node, 0));
}

Expression* voidValue(Expression* expr) {
    expr->type = voidType();
}

Instruction* analyzeFunction(Node* node) {
    expectNode(node, NODE_TYPE_FUNCTION);

    Instruction* ret = malloc(sizeof(Instruction));
    ret->kind = INSTRUCTION_KIND_FUNCTION;

    bool is_public   = analyzeAccess(getNode(node, 0));
    bool is_inline   = analyzeInlining(getNode(node, 1));
    const char* name = getIdentifier(getNode(node, 2));
    Vector params    = analyzeParameters(getNode(node, 3));
    Type* ret_type;
    if (getNode(node, 4)->type != -1)
        ret_type = analyzeFnRetType(getNode(node, 4));
    else
        ret_type = voidType();

    Instruction* body;
    if (getNode(node, 5)->type != -1)
        body = analyzeExecInstr(getNode(node, 5));
    else {
        body->kind = INSTRUCTION_KIND_EXPRESSION;
        voidValue(&body->expr);
    }

    ret->function.body = body;
    ret->function.parameters = params;
    ret->function.is_inline = is_inline;
    ret->function.is_public = is_public;

    return ret;
}

Instruction* analyzeCoroutine(Node* node) {
    expectNode(node, NODE_TYPE_COROUTINE);

    Instruction* ret = malloc(sizeof(Instruction));
    ret->kind = INSTRUCTION_KIND_FUNCTION;

    bool is_public   = analyzeAccess(getNode(node, 0));
    bool is_inline   = analyzeInlining(getNode(node, 1));
    const char* name = getIdentifier(getNode(node, 2));
    Vector params    = analyzeParameters(getNode(node, 3));
    Type* ret_type;
    if (getNode(node, 4)->type != -1)
        ret_type = analyzeFnRetType(getNode(node, 4));
    else
        ret_type = voidType();

    Instruction* body;
    if (getNode(node, 5)->type != -1)
        body = analyzeExecInstr(getNode(node, 5));
    else {
        body->kind = INSTRUCTION_KIND_EXPRESSION;
        voidValue(&body->expr);
    }

    ret->function.body = body;
    ret->function.parameters = params;
    ret->function.is_inline = is_inline;
    ret->function.is_public = is_public;

    return ret;
}

Expression* analyzeStringLiteral(Node* node) {
    expectNode(node, NODE_TYPE_STRING_LITERAL);

    Expression* ret = malloc(sizeof(Expression));
    ret->string = getIdentifier(node);
    ret->operation = OPERATION_VALUE_STRING;
    ret->type = getArray(node->token->length, getType("u8"));

    return ret;
}
Expression* analyzeNumberLiteral(Node* node) {
    expectNode(node, NODE_TYPE_NUMBER_LITERAL);

    Expression* ret = malloc(sizeof(Expression));
    ret->number = getIdentifier(node);
    ret->operation = OPERATION_VALUE_NUMBER;
    ret->type = getType("ssize");

    return ret;
}

Expression* analyzeValue(Node* node) {
    expectNode(node, NODE_TYPE_VALUE);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_STRING_LITERAL)
        return analyzeStringLiteral(child);
    else if (child->type == NODE_TYPE_NUMBER_LITERAL)
        return analyzeNumberLiteral(child);
    else if (child->type == NODE_TYPE_IDENTIFIER)
        return getVariable(getIdentifier(child));
    else if (child->type == NODE_TYPE_PAREN_SCOPE)
        return analyzeParenScope(child);
    else if (child->type == NODE_TYPE_BRACE_SCOPE)
        return analyzeBraceScope(child);
    else
        unexpectedNode(node);
}

Vector analyzeArgs(Node* node) {
    expectNode(node, NODE_TYPE_ARGS);

    Vector ret = vectorNew();

    usize i = 0;
    while (i < node->size) {
        vectorPushBack(ret, analyzeExpression(getNode(node, i)));
        i++;
    }

    return ret;
}

Expression* analyzeCall(Node* node) {
    expectNode(node, NODE_TYPE_CALL);

    Expression* unary = analyzePostfixUnary(getNode(node, 0));
    Vector      args  = analyzeArgs(getNode(node, 1)); //std::vector<Expression*>

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = unary;
    ret->operation = OPERATION_UNARY_CALL;
    ret->args = args;
    ret->type = useCall(unary->type, argsToTypes(args));

    return ret;
}
Expression* analyzeGetField(Node* node) {
    expectNode(node, NODE_TYPE_GET_FIELD);

    Expression* unary = analyzePostfixUnary(getNode(node, 0));
    const char* name  = getIdentifier(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = unary;
    ret->operation = OPERATION_UNARY_GET_FIELD;
    ret->name = name;

    return ret;
}
Expression* analyzeGetElement(Node* node) {
    expectNode(node, NODE_TYPE_CALL);

    Expression* unary = analyzePostfixUnary(getNode(node, 0));
    Vector      args  = analyzeArgs(getNode(node, 1)); //std::vector<Expression*>

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = unary;
    ret->operation = OPERATION_UNARY_GET_ELEMENT;
    ret->args = args;

    return ret;
}
Expression* analyzeDereference(Node* node) {
    expectNode(node, NODE_TYPE_DEREFERENCE);

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = analyzePostfixUnary(getNode(node, 0));
    ret->operation = OPERATION_UNARY_DEREFERENCE;

    return ret;
}
Expression* analyzePostfixUnary(Node* node) {
    expectNode(node, NODE_TYPE_OPERAND);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_CALL)
        return analyzeCall(child);
    else if (child->type == NODE_TYPE_GET_FIELD)
        return analyzeGetField(child);
    else if (child->type == NODE_TYPE_GET_ELEMENT)
        return analyzeGetElement(child);
    else if (child->type == NODE_TYPE_DEREFERENCE)
        return analyzeDereference(child);
    else if (child->type == NODE_TYPE_VALUE)
        return analyzeValue(child);
    else
        unexpectedNode(child);
}

Expression* analyzeGetAddress(Node* node) {
    expectNode(node, NODE_TYPE_GET_ADDRESS);
    
    Node* child = getNode(node, 0);

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = analyzeOperand(child);
    ret->operation = OPERATION_UNARY_GET_ADDRESS;

    return ret;
}
Expression* analyzePreInc(Node* node) {
    expectNode(node, NODE_TYPE_GET_ADDRESS);
    
    Node* child = getNode(node, 0);

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = analyzeOperand(child);
    ret->operation = OPERATION_UNARY_PRE_INC;

    return ret;
}
Expression* analyzePreDec(Node* node) {
    expectNode(node, NODE_TYPE_GET_ADDRESS);
    
    Node* child = getNode(node, 0);

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = analyzeOperand(child);
    ret->operation = OPERATION_UNARY_PRE_DEC;

    return ret;
}
Expression* analyzeOperand(Node* node) {
    expectNode(node, NODE_TYPE_OPERAND);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_GET_ADDRESS)
        return analyzeGetAddress(child);
    else if (child->type == NODE_TYPE_PRE_INC)
        return analyzePreInc(child);
    else if (child->type == NODE_TYPE_PRE_DEC)
        return analyzePreDec(child);
    else if (child->type == NODE_TYPE_POSTFIX_UNARY)
        return analyzePostfixUnary(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprMul(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_MUL);

    Expression* op1 = analyzeExprStep11(getNode(node, 0));
    Expression* op2 = analyzeOperand(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_MUL;

    return ret;
}
Expression* analyzeExprDiv(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_DIV);

    Expression* op1 = analyzeExprStep11(getNode(node, 0));
    Expression* op2 = analyzeOperand(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_DIV;

    return ret;
}
Expression* analyzeExprMod(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_MOD);

    Expression* op1 = analyzeExprStep11(getNode(node, 0));
    Expression* op2 = analyzeOperand(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_MOD;

    return ret;
}
Expression* analyzeExprStep11(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP11);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_MUL)
        return analyzeExprMul(child);
    else if (child->type == NODE_TYPE_EXPR_DIV)
        return analyzeExprDiv(child);
    else if (child->type == NODE_TYPE_EXPR_MOD)
        return analyzeExprMod(child);
    else if (child->type == NODE_TYPE_OPERAND)
        return analyzeOperand(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprAdd(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_ADD);

    Expression* op1 = analyzeExprStep10(getNode(node, 0));
    Expression* op2 = analyzeExprStep11(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_ADD;

    return ret;
}
Expression* analyzeExprSub(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SUB);

    Expression* op1 = analyzeExprStep10(getNode(node, 0));
    Expression* op2 = analyzeExprStep11(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SUB;

    return ret;
}
Expression* analyzeExprStep10(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP10);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_ADD)
        return analyzeExprAdd(child);
    else if (child->type == NODE_TYPE_EXPR_SUB)
        return analyzeExprSub(child);
    else if (child->type == NODE_TYPE_EXPR_STEP11)
        return analyzeExprStep11(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprShl(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SHL);

    Expression* op1 = analyzeExprStep9(getNode(node, 0));
    Expression* op2 = analyzeExprStep10(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SHL;

    return ret;
}
Expression* analyzeExprShr(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SHR);

    Expression* op1 = analyzeExprStep9(getNode(node, 0));
    Expression* op2 = analyzeExprStep10(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SHR;

    return ret;
}
Expression* analyzeExprStep9(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP9);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_SHL)
        return analyzeExprShl(child);
    else if (child->type == NODE_TYPE_EXPR_SHR)
        return analyzeExprShr(child);
    else if (child->type == NODE_TYPE_EXPR_STEP10)
        return analyzeExprStep10(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprLess(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_LESS);

    Expression* op1 = analyzeExprStep8(getNode(node, 0));
    Expression* op2 = analyzeExprStep9(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_LESS;

    return ret;
}
Expression* analyzeExprGreater(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_GREATER);

    Expression* op1 = analyzeExprStep8(getNode(node, 0));
    Expression* op2 = analyzeExprStep9(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_GREATER;

    return ret;
}
Expression* analyzeExprELess(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_ELESS);

    Expression* op1 = analyzeExprStep8(getNode(node, 0));
    Expression* op2 = analyzeExprStep9(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_ELESS;

    return ret;
}
Expression* analyzeExprEGreater(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_EGREATER);

    Expression* op1 = analyzeExprStep8(getNode(node, 0));
    Expression* op2 = analyzeExprStep9(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_EGREATER;

    return ret;
}
Expression* analyzeExprStep8(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP8);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_LESS)
        return analyzeExprLess(child);
    else if (child->type == NODE_TYPE_EXPR_GREATER)
        return analyzeExprGreater(child);
    else if (child->type == NODE_TYPE_EXPR_ELESS)
        return analyzeExprELess(child);
    else if (child->type == NODE_TYPE_EXPR_EGREATER)
        return analyzeExprEGreater(child);
    else if (child->type == NODE_TYPE_EXPR_STEP9)
        return analyzeExprStep9(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprNotEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_NOT_EQUALS);

    Expression* op1 = analyzeExprStep7(getNode(node, 0));
    Expression* op2 = analyzeExprStep8(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_NOT_EQUALS;

    return ret;
}
Expression* analyzeExprEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_EQUALS);

    Expression* op1 = analyzeExprStep7(getNode(node, 0));
    Expression* op2 = analyzeExprStep8(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_EQUALS;

    return ret;
}
Expression* analyzeExprStep7(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP6);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_NOT_EQUALS)
        return analyzeExprNotEquals(child);
    else if (child->type == NODE_TYPE_EXPR_EQUALS)
        return analyzeExprEquals(child);
    else if (child->type == NODE_TYPE_EXPR_STEP8)
        return analyzeExprStep8(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprAnd(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_AND);

    Expression* op1 = analyzeExprStep6(getNode(node, 0));
    Expression* op2 = analyzeExprStep7(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_AND;

    return ret;
}
Expression* analyzeExprStep6(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP6);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_AND)
        return analyzeExprAnd(child);
    else if (child->type == NODE_TYPE_EXPR_STEP7)
        return analyzeExprStep7(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprXor(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_XOR);

    Expression* op1 = analyzeExprStep5(getNode(node, 0));
    Expression* op2 = analyzeExprStep6(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_XOR;

    return ret;
}
Expression* analyzeExprStep5(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP5);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_XOR)
        return analyzeExprXor(child);
    else if (child->type == NODE_TYPE_EXPR_STEP6)
        return analyzeExprStep6(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprOr(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_OR);

    Expression* op1 = analyzeExprStep4(getNode(node, 0));
    Expression* op2 = analyzeExprStep5(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_OR;

    return ret;
}
Expression* analyzeExprStep4(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP4);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_OR)
        return analyzeExprOr(child);
    else if (child->type == NODE_TYPE_EXPR_STEP5)
        return analyzeExprStep5(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprLAnd(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_LAND);

    Expression* op1 = analyzeExprStep3(getNode(node, 0));
    Expression* op2 = analyzeExprStep4(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_LAND;

    return ret;
}

Expression* analyzeExprStep3(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP3);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_LOR)
        return analyzeExprLAnd(child);
    else if (child->type == NODE_TYPE_EXPR_STEP4)
        return analyzeExprStep4(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprLOr(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_LOR);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep3(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_LOR;

    return ret;
}
Expression* analyzeExprStep2(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP2);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_LOR)
        return analyzeExprLOr(child);
    else if (child->type == NODE_TYPE_EXPR_STEP3)
        return analyzeExprStep3(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExprAddEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_ADD_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_ADD_EQUALS;

    return ret;
}
Expression* analyzeExprSubEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SUB_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SUB_EQUALS;

    return ret;
}
Expression* analyzeExprShlEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SHL_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SHL_EQUALS;

    return ret;
}
Expression* analyzeExprShrEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_SHR_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_SHR_EQUALS;

    return ret;
}
Expression* analyzeExprAndEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_AND_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_AND_EQUALS;

    return ret;
}
Expression* analyzeExprOrEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_OR_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_OR_EQUALS;

    return ret;
}
Expression* analyzeExprXorEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_XOR_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_XOR_EQUALS;

    return ret;
}
Expression* analyzeExprMulEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_MUL_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_MUL_EQUALS;

    return ret;
}
Expression* analyzeExprDivEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_DIV_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_DIV_EQUALS;

    return ret;
}
Expression* analyzeExprModEquals(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_MOD_EQUALS);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_MOD_EQUALS;

    return ret;
}
Expression* analyzeExprMov(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_MOV);

    Expression* op1 = analyzeExprStep2(getNode(node, 0));
    Expression* op2 = analyzeExprStep1(getNode(node, 1));

    Expression* ret = malloc(sizeof(Expression));
    ret->op1 = op1;
    ret->op2 = op2;
    ret->operation = OPERATION_MOV;

    return ret;
}

Expression* analyzeExprStep1(Node* node) {
    expectNode(node, NODE_TYPE_EXPR_STEP1);

    Node* child = getNode(node, 0);

    if (child->type == NODE_TYPE_EXPR_ADD_EQUALS)
        return analyzeExprAddEquals(child);
    else if (child->type == NODE_TYPE_EXPR_SUB_EQUALS)
        return analyzeExprSubEquals(child);
    else if (child->type == NODE_TYPE_EXPR_SHL_EQUALS)
        return analyzeExprShlEquals(child);
    else if (child->type == NODE_TYPE_EXPR_SHR_EQUALS)
        return analyzeExprShrEquals(child);
    else if (child->type == NODE_TYPE_EXPR_AND_EQUALS)
        return analyzeExprAndEquals(child);
    else if (child->type == NODE_TYPE_EXPR_OR_EQUALS)
        return analyzeExprOrEquals(child);
    else if (child->type == NODE_TYPE_EXPR_XOR_EQUALS)
        return analyzeExprXorEquals(child);
    else if (child->type == NODE_TYPE_EXPR_MUL_EQUALS)
        return analyzeExprMulEquals(child);
    else if (child->type == NODE_TYPE_EXPR_DIV_EQUALS)
        return analyzeExprDivEquals(child);
    else if (child->type == NODE_TYPE_EXPR_MOD_EQUALS)
        return analyzeExprModEquals(child);
    else if (child->type == NODE_TYPE_EXPR_MOV)
        return analyzeExprMov(child);
    else if (child->type == NODE_TYPE_EXPR_STEP2)
        return analyzeExprStep2(child);
    else
        unexpectedNode(child);
}

Expression* analyzeExpression(Node* node) {
    expectNode(node, NODE_TYPE_EXPRESSION);

    return analyzeExprStep1(getNode(node, 0));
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

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_STRUCT;
    ret->struct_type.types = vectorNew();
    ret->struct_type.names = unorderedMapNew();
    ret->struct_type.default_values = unorderedMapNew();

    usize i = 0;
    while (i < node->size) {
        const char* name;
        Expression* init;

        Node* field = getNode(node, i);
        Type* type = analyzeField(field, &name, &init);

        vectorPushBack(ret->struct_type.types, type);
        if (name) unorderedMapInsert(ret->struct_type.names, name, (void*)i);
        if (init) unorderedMapUsizeInsert(ret->struct_type.default_values, i, init);
    }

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
            Type* new_type = malloc(sizeof(Type));
            new_type->kind = TYPE_KIND_BUFFER;
            new_type->buffer.source_type = *vectorGet(type->tuple, i);
            new_type->buffer.size = size;

            *vectorGet(type->tuple, i) = new_type;
        }
        return type;
    }

    Type* ret   = malloc(sizeof(Type));
    ret->kind   = TYPE_KIND_BUFFER;
    ret->buffer.source_type = type;
    ret->buffer.size = size;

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

    Type* ret = malloc(sizeof(Type));
    ret->kind = TYPE_KIND_FN_TYPE;
    ret->fn_type.parameters = analyzeParameters(getNode(node, 0));

    Node* child = getNode(node, 1);
    if (child->type == NODE_TYPE_FN_RET)
        ret->fn_type.ret = analyzeFnRetType(child);
    else
        ret->fn_type.ret = NULL;

    return ret;
}

Type* analyzeTypeName(Node* node) {
    expectNode(node, NODE_TYPE_TYPE_NAME);

    const char* name = getIdentifier(getNode(node, 0));

    return getType(name);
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
    types = vectorNew();
    variables = vectorNew();

    newContext();

    usize i = 0;
    while (i < 21) {
        addType(primitives[i].name, &primitives[i].type);
    }

    return analyzeProgram(node);
}