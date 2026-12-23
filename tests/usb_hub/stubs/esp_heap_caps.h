#pragma once
#include <stdlib.h>
#define MALLOC_CAP_DEFAULT 0
#define heap_caps_calloc(n, s, c) calloc(n, s)
#define heap_caps_free free
