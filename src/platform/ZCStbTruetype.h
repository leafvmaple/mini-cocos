#pragma once

#include "base/ZCStd.h"

#if defined(ZOCOS_FREESTANDING)
#include <stddef.h> // Compiler-provided size_t and NULL required by STB.
#include <sys/cstdlib.hpp>

#define STBTT_ifloor(x) static_cast<int>(mstd::floor(x))
#define STBTT_iceil(x) static_cast<int>(mstd::ceil(x))
#define STBTT_sqrt(x) mstd::sqrt(x)
#define STBTT_pow(x, y) mstd::pow(x, y)
#define STBTT_fmod(x, y) mstd::fmod(x, y)
#define STBTT_cos(x) mstd::cos(x)
#define STBTT_acos(x) mstd::acos(x)
#define STBTT_fabs(x) mstd::fabs(x)
#define STBTT_malloc(x, u) ((void)(u), mstd::malloc(x))
#define STBTT_free(x, u) ((void)(u), mstd::free(x))
#define STBTT_assert(x) assert(x)
#define STBTT_strlen(x) mstd::strlen(x)
#define STBTT_memcpy mstd::memcpy
#define STBTT_memset mstd::memset
#endif

#include <stb_truetype.h>
