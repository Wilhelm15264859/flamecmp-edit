#include "flame/option.h"
#include "flame/common.h"
#include <stddef.h>

const char* filename = NULL;

int parseopt(int argc, const char* const argv[]) {
    if (argc < 2) {
        return FAIL;
    }
    filename = argv[argc - 1];
    return OK;
}

const char* getfilename(void) {
    return filename;
}