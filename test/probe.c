#include <qdos.h>
int probe(void *p) { return (int)mt_free() + (int)((char *)p)[0]; }
