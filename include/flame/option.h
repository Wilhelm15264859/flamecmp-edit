#ifndef FLAME_OPTION_H
#define FLAME_OPTION_H

#include <stdbool.h>

int parseopt(int argc, const char* const argv[]);

const char* getfilename(void);
const char* getoutputfilename(void);
const char* const* getlinks(void);
int getlinkcount(void);
bool isirprint(void);
void clearlinks(void);

#endif /* FLAME_OPTION_H */