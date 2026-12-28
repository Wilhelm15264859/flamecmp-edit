#include "flame/common.h"

const char* getLastError( void);
bool hasErrors( void );

void error(char* msg, usize line, usize col);