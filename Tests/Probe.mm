#include "../Engine/RouterEngine.h"
#include <cstdio>
int main(){auto* s=RME_CopySnapshot();if(s){puts(s);RME_Free(s);return 0;}return 1;}
