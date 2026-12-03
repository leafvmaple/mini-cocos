#pragma once

#include "base/ZCActionInterval.h"

#include "base/ZCStd.h"

namespace zocos {

// Wraps an inner ActionInterval and feeds it a time value remapped through an
// easing curve, so a linear MoveTo/ScaleTo/etc. accelerates or decelerates.
// Mirrors cocos2d-x ActionEase: the wrapper shares the inner action's duration
// and forwards lifecycle calls, overriding only update() to apply tween().
class ActionEase : public ActionInterval {
public:
    void startWithTarget(Node* target) override;
    void stop() override;
    void update(float t) override;

protected:
    explicit ActionEase(ActionInterval* inner);
    ~ActionEase() override = default;

    virtual float tween(float t) const = 0;

    RefPtr<ActionInterval> _inner;
};

class EaseSineIn : public ActionEase {
public:
    [[nodiscard]] static EaseSineIn* create(ActionInterval* inner);

protected:
    explicit EaseSineIn(ActionInterval* inner);
    float tween(float t) const override;
};

class EaseSineOut : public ActionEase {
public:
    [[nodiscard]] static EaseSineOut* create(ActionInterval* inner);

protected:
    explicit EaseSineOut(ActionInterval* inner);
    float tween(float t) const override;
};

class EaseSineInOut : public ActionEase {
public:
    [[nodiscard]] static EaseSineInOut* create(ActionInterval* inner);

protected:
    explicit EaseSineInOut(ActionInterval* inner);
    float tween(float t) const override;
};

class EaseCubicIn : public ActionEase {
public:
    [[nodiscard]] static EaseCubicIn* create(ActionInterval* inner);

protected:
    explicit EaseCubicIn(ActionInterval* inner);
    float tween(float t) const override;
};

class EaseCubicOut : public ActionEase {
public:
    [[nodiscard]] static EaseCubicOut* create(ActionInterval* inner);

protected:
    explicit EaseCubicOut(ActionInterval* inner);
    float tween(float t) const override;
};

class EaseCubicInOut : public ActionEase {
public:
    [[nodiscard]] static EaseCubicInOut* create(ActionInterval* inner);

protected:
    explicit EaseCubicInOut(ActionInterval* inner);
    float tween(float t) const override;
};

// Rate-parameterized power eases (cocos2d-x EaseIn / EaseOut / EaseInOut). The
// `rate` exponent controls how sharply the curve eases; 1.0 is linear.
class EaseRateAction : public ActionEase {
protected:
    EaseRateAction(ActionInterval* inner, float rate);

    float _rate{1.f};
};

class EaseIn : public EaseRateAction {
public:
    [[nodiscard]] static EaseIn* create(ActionInterval* inner, float rate);

protected:
    EaseIn(ActionInterval* inner, float rate);
    float tween(float t) const override;
};

class EaseOut : public EaseRateAction {
public:
    [[nodiscard]] static EaseOut* create(ActionInterval* inner, float rate);

protected:
    EaseOut(ActionInterval* inner, float rate);
    float tween(float t) const override;
};

class EaseInOut : public EaseRateAction {
public:
    [[nodiscard]] static EaseInOut* create(ActionInterval* inner, float rate);

protected:
    EaseInOut(ActionInterval* inner, float rate);
    float tween(float t) const override;
};

} // namespace zocos
