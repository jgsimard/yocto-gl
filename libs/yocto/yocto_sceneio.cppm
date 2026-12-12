export module yocto.sceneio;

import std.compat;
export import yocto.scene;
export import yocto.imageio;
export import yocto.shapeio;
export import yocto.textureio;

export extern "C++" {
#include "yocto_sceneio.h"
}
