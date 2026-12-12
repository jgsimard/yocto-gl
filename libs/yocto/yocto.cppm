// Standard declarations come from std.compat. Macro headers and third-party
// declarations belong in the global module fragment.
module;

#include <climits>  // UINT_MAX
#include <cstdio>  // stdout

#ifdef YOCTO_CUDA
#include <cuda.h>
#include <optix.h>
#endif

export module yocto;

import std.compat;

export import yocto.modelio;
export import yocto.pbrtio;

// C++ language linkage preserves global-module ownership and the existing ABI.
// The headers remain the single source of declarations and inline definitions.
export extern "C++" {
#include "yocto_math.h"
#include "yocto_color.h"
#include "yocto_geometry.h"
#include "yocto_sampling.h"
#include "yocto_shading.h"
#include "yocto_animation.h"
#include "yocto_image.h"
#include "yocto_shape.h"
#include "yocto_modeling.h"
#include "yocto_scene.h"
#include "yocto_bvh.h"
#include "yocto_ebvh.h"
#include "yocto_trace.h"
#include "yocto_sceneio.h"
#include "yocto_cli.h"
#include "yocto_diagram.h"
#include "yocto_gui.h"
#include "yocto_cutrace.h"
}
