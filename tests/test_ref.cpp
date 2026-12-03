#include "ZCTestFramework.h"

#include "base/ZCAutoreleasePool.h"
#include "base/ZCRef.h"
#include "base/ZCRefPtr.h"
#include "base/ZCStd.h"

using namespace zocos;

namespace {
// Ref's constructor/destructor are protected; a trivial subclass exposes them.
struct Probe : public Ref {
    Probe() = default;
};
} // namespace

ZC_TEST(ref_retain_release_lifecycle) {
    const mstd::size_t before = Ref::getLiveCount();

    auto* p = new Probe();
    ZC_CHECK_EQ(Ref::getLiveCount(), before + 1);
    ZC_CHECK_EQ(p->getReferenceCount(), 1u);

    p->retain();
    ZC_CHECK_EQ(p->getReferenceCount(), 2u);

    p->release();
    ZC_CHECK_EQ(p->getReferenceCount(), 1u);
    ZC_CHECK_EQ(Ref::getLiveCount(), before + 1);

    p->release(); // refcount hits 0 -> delete
    ZC_CHECK_EQ(Ref::getLiveCount(), before);
}

ZC_TEST(ref_autorelease_pool_drains_on_scope_exit) {
    const mstd::size_t before = Ref::getLiveCount();
    {
        AutoreleasePool pool("test pool");
        auto* p = new Probe();
        p->autorelease();
        ZC_CHECK_EQ(pool.size(), static_cast<mstd::size_t>(1));
        ZC_CHECK_EQ(Ref::getLiveCount(), before + 1);
    }
    // Pool destructor releases the autoreleased object, which frees it.
    ZC_CHECK_EQ(Ref::getLiveCount(), before);
}

ZC_TEST(ref_retained_object_survives_pool) {
    const mstd::size_t before = Ref::getLiveCount();
    Probe* survivor = nullptr;
    {
        AutoreleasePool pool("test pool");
        survivor = new Probe();
        survivor->autorelease();
        survivor->retain(); // refcount 2: one for the pool, one for us
    }
    // Pool released its reference; ours keeps it alive.
    ZC_CHECK_EQ(Ref::getLiveCount(), before + 1);
    ZC_CHECK_EQ(survivor->getReferenceCount(), 1u);
    survivor->release();
    ZC_CHECK_EQ(Ref::getLiveCount(), before);
}

ZC_TEST(ref_ptr_raii_copy_move_and_conversion) {
    const mstd::size_t before = Ref::getLiveCount();
    {
        AutoreleasePool pool("ref_ptr pool");
        auto* raw = new Probe();
        raw->autorelease();

        RefPtr<Probe> a(raw);
        ZC_CHECK(static_cast<bool>(a));
        ZC_CHECK(a == raw);
        ZC_CHECK(a != nullptr);
        ZC_CHECK_EQ(raw->getReferenceCount(), 2u); // pool + a

        RefPtr<Probe> b(a);
        ZC_CHECK_EQ(raw->getReferenceCount(), 3u);
        ZC_CHECK(a == b);

        // Self-assignment must be a no-op.
        b = b;
        ZC_CHECK_EQ(raw->getReferenceCount(), 3u);

        // Move transfers ownership without changing refcount.
        RefPtr<Probe> c(mstd::move(b));
        ZC_CHECK(!b);
        ZC_CHECK(b == nullptr);
        ZC_CHECK(c == raw);
        ZC_CHECK_EQ(raw->getReferenceCount(), 3u);

        // Converting copy/move to base RefPtr<Ref>.
        RefPtr<Ref> baseCopy(c);
        ZC_CHECK_EQ(raw->getReferenceCount(), 4u);
        RefPtr<Ref> baseMove(mstd::move(c));
        ZC_CHECK(!c);
        ZC_CHECK(baseMove == baseCopy);
        ZC_CHECK_EQ(raw->getReferenceCount(), 4u);

        a.reset();
        ZC_CHECK(!a);
        ZC_CHECK_EQ(raw->getReferenceCount(), 3u);
    }
    ZC_CHECK_EQ(Ref::getLiveCount(), before);
}

ZC_TEST(ref_ptr_reset_is_reentrancy_safe) {
    struct ReentrantProbe : public Ref {
        RefPtr<ReentrantProbe>* ownerSlot{};
        ReentrantProbe** observedOut{};
        bool* destroyedFlag{};

        ~ReentrantProbe() override {
            if (ownerSlot && observedOut) {
                *observedOut = ownerSlot->get();
            }
            if (destroyedFlag) {
                *destroyedFlag = true;
            }
        }
    };

    const mstd::size_t before = Ref::getLiveCount();
    bool firstDestroyed = false;
    ReentrantProbe* seenDuringDestroy = nullptr;
    {
        RefPtr<ReentrantProbe> slot;
        auto* first = new ReentrantProbe();
        first->ownerSlot = &slot;
        first->observedOut = &seenDuringDestroy;
        first->destroyedFlag = &firstDestroyed;
        slot.reset(first);
        first->release(); // slot is now the sole owner (refcount == 1)

        auto* second = new ReentrantProbe();
        // Resetting slot must update slot._ptr to `second` BEFORE releasing `first`.
        slot.reset(second);
        second->release();

        ZC_CHECK(firstDestroyed);
        ZC_CHECK(seenDuringDestroy == second);
        ZC_CHECK(slot.get() == second);

        slot.reset();
        ZC_CHECK(!slot);
    }
    ZC_CHECK_EQ(Ref::getLiveCount(), before);
}
