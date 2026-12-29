#include "flame/option.h"
#include "flame/common.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char* __input_filename = NULL;
static const char* __output_filename = NULL;
static const char** __links = NULL;
static usize __linkcount = 0;
static bool __ir_print = false;


int parseopt(int argc, const char* const argv[]) {
    if (argc < 2) {
        return FAIL;
    }
    enum {
        STATE_INPUT_FILENAME = 0,
        STATE_OUTPUT_FILENAME,
        STATE_LINK,
    } state = STATE_INPUT_FILENAME;
    usize capacity = 4;
    const char** links = calloc(capacity, sizeof(const char*));
    usize index = 0;
    for (int argi = 1; argi < argc; argi++) {
        switch (state)
        {
        case STATE_INPUT_FILENAME:
            if (argv[argi][0] == '-') {
                if (strcmp(argv[argi], "-o") == 0 || strcmp(argv[argi], "--output") == 0) {
                    state = STATE_OUTPUT_FILENAME;
                } else if (strcmp(argv[argi], "--input") == 0) {
                    state = STATE_INPUT_FILENAME;
                } else if (strcmp(argv[argi], "--ir-print") == 0) {
                    __ir_print = true;
                    state = STATE_INPUT_FILENAME;
                }  else if (strcmp(argv[argi], "--link") == 0 || strcmp(argv[argi], "-l") == 0) {
                    state = STATE_LINK;
                }
            }
            else __input_filename = argv[argi];
            break;
        case STATE_OUTPUT_FILENAME:
            if (argv[argi][0] == '-') {
                return FAIL;
            }
            __output_filename = argv[argi];
            state = STATE_INPUT_FILENAME;
            break;
        case STATE_LINK:
            if (argv[argi][0] == '-') {
                free(links);
                return FAIL;
            } else if (index % 4 == 0 && index > 0) {
                capacity += 4;
                links = realloc(links, capacity * sizeof(const char*));
            }
            links[index] = argv[argi];
            index++;
            state = STATE_INPUT_FILENAME;
            break;
        default:
            break;
        }
    }
    __linkcount = index;
    for (int i = 0; i < __linkcount; i++) {
        printf("link %d: %s\n", i, links[i]);
    }
    __links = links;
    return OK;
}

const char* getfilename(void) {
    return __input_filename;
}
const char* getoutputfilename(void) {
    return __input_filename;
}
const char* const* getlinks(void) {
    return __links;
}
const bool isirprint(void) {
    return __ir_print;
}
void clearlinks(void) {
    free(__links);
}