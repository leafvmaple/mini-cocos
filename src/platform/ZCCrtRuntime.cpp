// C++ allocation ABI for zstl consumers using a platform C runtime.
#include "base/ZCStd.h"
#include <sys/cstdlib.hpp>

void* operator new(sys::size_t size) {
    void* memory = sys::malloc(size ? size : 1);
    if (!memory)
        sys::abort();
    return memory;
}
void* operator new[](sys::size_t size) { return ::operator new(size); }
void* operator new(sys::size_t size, const sys::nothrow_t&) noexcept {
    return sys::malloc(size ? size : 1);
}
void* operator new[](sys::size_t size, const sys::nothrow_t& tag) noexcept {
    return ::operator new(size, tag);
}
void operator delete(void* memory) noexcept { sys::free(memory); }
void operator delete[](void* memory) noexcept { sys::free(memory); }
void operator delete(void* memory, sys::size_t) noexcept { sys::free(memory); }
void operator delete[](void* memory, sys::size_t) noexcept { sys::free(memory); }
void operator delete(void* memory, const sys::nothrow_t&) noexcept { sys::free(memory); }
void operator delete[](void* memory, const sys::nothrow_t&) noexcept { sys::free(memory); }
