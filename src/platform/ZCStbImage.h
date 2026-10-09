#pragma once

#include "base/ZCStd.h"

#if defined(ZOCOS_FREESTANDING)
#include <sys/cstdlib.hpp>

#if defined(STB_IMAGE_IMPLEMENTATION) && !defined(ZSTL_RUNTIME_DECLARATIONS_PROVIDED)
// STB's unqualified C calls are confined to its implementation translation unit.
using sys::abs;
using sys::strcmp;
using sys::strncmp;
#endif

#define STBI_NO_STANDARD_LIB_HEADERS
#define STBI_MALLOC(size) mstd::malloc(size)
#define STBI_REALLOC(pointer, size) mstd::realloc(pointer, size)
#define STBI_FREE(pointer) mstd::free(pointer)
#define STBI_ASSERT(x) assert(x)
#endif

// Engine file access goes through FileUtils, then memory decoding.
#define STBI_NO_STDIO
#include <stb_image.h>
