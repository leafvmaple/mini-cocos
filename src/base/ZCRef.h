#pragma once

#include "base/ZCStd.h"

namespace zocos {

class Ref {
public:
    Ref(const Ref&) = delete;
    Ref& operator=(const Ref&) = delete;
    Ref(Ref&&) = delete;
    Ref& operator=(Ref&&) = delete;

    void retain();
    void release();
    void autorelease();
    static mstd::size_t getLiveCount();

    unsigned int getReferenceCount() const noexcept { return _referenceCount; }

protected:
    Ref();
    virtual ~Ref();

private:
    static mstd::size_t s_liveCount;
    unsigned int _referenceCount{1};
};

} // namespace zocos
