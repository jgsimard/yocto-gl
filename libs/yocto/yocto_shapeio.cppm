export module yocto.shapeio;

import std.compat;
export import yocto.shape;
export import yocto.fileio;

export extern "C++" {
#include "yocto_shapeio.h"
}
