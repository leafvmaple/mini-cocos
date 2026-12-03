#pragma once


#include "base/ZCStd.h"
#include "base/ZCAction.h"
#include "base/ZCAnimation.h"


namespace zocos {

class ActionInterval : public FiniteTimeAction {
public:
    void startWithTarget(Node* target) override;
    void step(float dt) override;
    bool isDone() const override;

    // Maps normalized time t in [0, 1] onto the action's effect. Public (as in
    // cocos2d-x) so wrappers like ActionEase can drive an inner interval through
    // a remapped t.
    virtual void update(float t) = 0;

protected:
    explicit ActionInterval(float duration);

private:
    float _elapsed{};
    bool _firstTick{true};
};

class MoveTo : public ActionInterval {
public:
    [[nodiscard]] static MoveTo* create(float duration, const Vec2& endPosition);

    void startWithTarget(Node* target) override;

protected:
    MoveTo(float duration, const Vec2& endPosition);
    void update(float t) override;

private:
    Vec2 _startPosition{};
    Vec2 _delta{};
    Vec2 _endPosition{};
};

class MoveBy : public ActionInterval {
public:
    [[nodiscard]] static MoveBy* create(float duration, const Vec2& deltaPosition);

    void startWithTarget(Node* target) override;

protected:
    MoveBy(float duration, const Vec2& deltaPosition);
    void update(float t) override;

private:
    Vec2 _startPosition{};
    Vec2 _deltaPosition{};
};

class RotateTo : public ActionInterval {
public:
    [[nodiscard]] static RotateTo* create(float duration, float endRotation);

    void startWithTarget(Node* target) override;

protected:
    RotateTo(float duration, float endRotation);
    void update(float t) override;

private:
    float _startRotation{};
    float _deltaRotation{};
    float _endRotation{};
};

class RotateBy : public ActionInterval {
public:
    [[nodiscard]] static RotateBy* create(float duration, float deltaRotation);

    void startWithTarget(Node* target) override;

protected:
    RotateBy(float duration, float deltaRotation);
    void update(float t) override;

private:
    float _startRotation{};
    float _deltaRotation{};
};

class ScaleTo : public ActionInterval {
public:
    [[nodiscard]] static ScaleTo* create(float duration, const Vec2& endScale);

    void startWithTarget(Node* target) override;

protected:
    ScaleTo(float duration, const Vec2& endScale);
    void update(float t) override;

private:
    Vec2 _startScale{};
    Vec2 _deltaScale{};
    Vec2 _endScale{};
};

class ScaleBy : public ActionInterval {
public:
    [[nodiscard]] static ScaleBy* create(float duration, const Vec2& deltaScale);

    void startWithTarget(Node* target) override;

protected:
    ScaleBy(float duration, const Vec2& deltaScale);
    void update(float t) override;

private:
    Vec2 _startScale{};
    Vec2 _deltaScale{};
};

class FadeTo : public ActionInterval {
public:
    [[nodiscard]] static FadeTo* create(float duration, float endOpacity);

    void startWithTarget(Node* target) override;

protected:
    FadeTo(float duration, float endOpacity);
    void update(float t) override;

private:
    float _startOpacity{1.f};
    float _deltaOpacity{};
    float _endOpacity{1.f};
};

class DelayTime : public ActionInterval {
public:
    [[nodiscard]] static DelayTime* create(float duration);

protected:
    explicit DelayTime(float duration);
    void update(float t) override;
};

class Animate : public ActionInterval {
public:
    [[nodiscard]] static Animate* create(Animation* animation);

    ~Animate() override;
    void startWithTarget(Node* target) override;

protected:
    explicit Animate(Animation* animation);
    void update(float t) override;

private:
    RefPtr<Animation> _animation;
    mstd::size_t _lastFrameIndex{static_cast<mstd::size_t>(-1)};
};

} // namespace zocos
