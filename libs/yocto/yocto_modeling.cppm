module;

#include <climits>

export module yocto.modeling;

import std.compat;
export import yocto.image;
export import yocto.shape;

export extern "C++" {
#include "yocto_modeling.h"
}
