// Low-level model I/O deliberately has no dependency on Yocto's math types.

export module yocto.modelio;

import std.compat;

export extern "C++" {
#include "yocto_modelio.h"
}
