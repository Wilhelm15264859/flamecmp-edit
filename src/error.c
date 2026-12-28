#include "flame/error.h"
#include <stdio.h>
#include <stdlib.h>

#include "flame/error.h"

void error(char* msg, usize line, usize col) {
    printf("\033[1;31m" "[Error]:\n" "\033[0m");
    printf("\033[31m" "\t" "at %d:%d => %s\n" "\033[0m",
           line, col, msg);

    exit(1);
}