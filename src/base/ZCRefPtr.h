#pragma once

#include "base/ZCRef.h"
#include "base/ZCStd.h"

namespace zocos {

// Lightweight intrusive smart pointer for Ref-derived objects.
// Retains on acquisition and releases on destruction or reset.
// Safe with forward-declared T as long as operations touching T (construction
// from T*, copy, reset, destruction) are instantiated where T is complete.
template <typename T>
class RefPtr {
public:
    constexpr RefPtr() noexcept = default;
    constexpr RefPtr(decltype(nullptr)) noexcept {}

    explicit RefPtr(T* ptr) noexcept : _ptr(ptr) { retainIfNotNull(_ptr); }

    RefPtr(const RefPtr& other) noexcept : _ptr(other._ptr) { retainIfNotNull(_ptr); }

    template <typename U,
              typename mstd::enable_if<mstd::is_convertible<U*, T*>::value, int>::type = 0>
    RefPtr(const RefPtr<U>& other) noexcept : _ptr(other._ptr) {
        retainIfNotNull(_ptr);
    }

    RefPtr(RefPtr&& other) noexcept : _ptr(mstd::exchange(other._ptr, nullptr)) {}

    template <typename U,
              typename mstd::enable_if<mstd::is_convertible<U*, T*>::value, int>::type = 0>
    RefPtr(RefPtr<U>&& other) noexcept : _ptr(mstd::exchange(other._ptr, nullptr)) {}

    ~RefPtr() { reset(); }

    RefPtr& operator=(const RefPtr& other) noexcept {
        reset(other._ptr);
        return *this;
    }

    template <typename U,
              typename mstd::enable_if<mstd::is_convertible<U*, T*>::value, int>::type = 0>
    RefPtr& operator=(const RefPtr<U>& other) noexcept {
        reset(other._ptr);
        return *this;
    }

    RefPtr& operator=(RefPtr&& other) noexcept {
        if (this != &other) {
            T* old = mstd::exchange(_ptr, mstd::exchange(other._ptr, nullptr));
            releaseIfNotNull(old);
        }
        return *this;
    }

    template <typename U,
              typename mstd::enable_if<mstd::is_convertible<U*, T*>::value, int>::type = 0>
    RefPtr& operator=(RefPtr<U>&& other) noexcept {
        T* old = mstd::exchange(_ptr, mstd::exchange(other._ptr, nullptr));
        releaseIfNotNull(old);
        return *this;
    }

    RefPtr& operator=(T* ptr) noexcept {
        reset(ptr);
        return *this;
    }

    RefPtr& operator=(decltype(nullptr)) noexcept {
        reset();
        return *this;
    }

    void reset(T* ptr = nullptr) noexcept {
        if (_ptr == ptr) {
            return;
        }
        retainIfNotNull(ptr);
        T* old = mstd::exchange(_ptr, ptr);
        releaseIfNotNull(old);
    }

    void swap(RefPtr& other) noexcept { mstd::swap(_ptr, other._ptr); }

    [[nodiscard]] T* get() const noexcept { return _ptr; }
    T& operator*() const noexcept { return *_ptr; }
    T* operator->() const noexcept { return _ptr; }
    explicit operator bool() const noexcept { return _ptr != nullptr; }

private:
    template <typename U>
    friend class RefPtr;

    static void retainIfNotNull(T* ptr) noexcept {
        static_assert(mstd::is_convertible<T*, const Ref*>::value,
                      "RefPtr<T> requires T to publicly derive from Ref");
        if (ptr) {
            ptr->retain();
        }
    }

    static void releaseIfNotNull(T* ptr) noexcept {
        static_assert(mstd::is_convertible<T*, const Ref*>::value,
                      "RefPtr<T> requires T to publicly derive from Ref");
        if (ptr) {
            ptr->release();
        }
    }

    T* _ptr{};
};

template <typename T, typename U>
constexpr bool operator==(const RefPtr<T>& lhs, const RefPtr<U>& rhs) noexcept {
    return lhs.get() == rhs.get();
}

template <typename T, typename U>
constexpr bool operator!=(const RefPtr<T>& lhs, const RefPtr<U>& rhs) noexcept {
    return !(lhs == rhs);
}

template <typename T>
constexpr bool operator==(const RefPtr<T>& lhs, const T* rhs) noexcept {
    return lhs.get() == rhs;
}

template <typename T>
constexpr bool operator==(const T* lhs, const RefPtr<T>& rhs) noexcept {
    return lhs == rhs.get();
}

template <typename T>
constexpr bool operator!=(const RefPtr<T>& lhs, const T* rhs) noexcept {
    return !(lhs == rhs);
}

template <typename T>
constexpr bool operator!=(const T* lhs, const RefPtr<T>& rhs) noexcept {
    return !(lhs == rhs);
}

template <typename T>
constexpr bool operator==(const RefPtr<T>& lhs, decltype(nullptr)) noexcept {
    return lhs.get() == nullptr;
}

template <typename T>
constexpr bool operator==(decltype(nullptr), const RefPtr<T>& rhs) noexcept {
    return rhs.get() == nullptr;
}

template <typename T>
constexpr bool operator!=(const RefPtr<T>& lhs, decltype(nullptr)) noexcept {
    return lhs.get() != nullptr;
}

template <typename T>
constexpr bool operator!=(decltype(nullptr), const RefPtr<T>& rhs) noexcept {
    return rhs.get() != nullptr;
}

} // namespace zocos
