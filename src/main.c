#include <stdio.h>
#include "flame/common.h"
#include "flame/lexer.h"
#include "flame/parser.h"

int main ( int argc, const char* const argv[]) {
    if (argc < 2) {
        fprintf(stderr, "No input files specified\n");
        return FAIL;
    }
    return OK;
}