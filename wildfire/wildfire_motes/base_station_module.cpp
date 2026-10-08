

#include <stdio.h>
void cpp_process(void) { printf("Hello from cpp\n"); }
extern "C" void wrapper_process(void) { return cpp_process(); }
