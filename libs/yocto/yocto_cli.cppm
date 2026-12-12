module;

#include <cstdio>

export module yocto.cli;

import std.compat;

export extern "C++" {
#include "yocto_cli.h"
}
