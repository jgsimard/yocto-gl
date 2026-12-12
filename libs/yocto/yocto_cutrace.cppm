module;

#ifdef YOCTO_CUDA
#include <cuda.h>
#include <optix.h>
#endif

export module yocto.cutrace;

import std.compat;
export import yocto.trace;

export extern "C++" {
#include "yocto_cutrace.h"
}
