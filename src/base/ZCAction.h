#pragma once

#include "base/ZCRef.h"
#include "base/ZCRefPtr.h"

#include "base/ZCStd.h"

namespace zocos {

class Node;

class Action : public Ref {
public:
    static constexpr int InvalidTag = -1;

    ~Action() override = default;

    virtual void startWithTarget(Node* target);
    virtual void stop();

    virtual void step(float dt) = 0;
    virtual bool isDone() const = 0;

    Node* getTarget() const noexcept { return _target; }
    Node* getOriginalTarget() const noexcept { return _originalTarget; }

    void setTag(int tag) noexcept { _tag = tag; }
    int getTag() const noexcept { return _tag; }

protected:
    Action() = default;

    Node* _target{};
    Node* _originalTarget{};
    int _tag{InvalidTag};
};

class FiniteTimeAction : public Action {
public:
    float getDuration() const { return _duration; }

protected:
    explicit FiniteTimeAction(float duration);

    float _duration{};
};

class ActionInstant : public FiniteTimeAction {
public:
    void startWithTarget(Node* target) override;
    void step(float dt) override;
    bool isDone() const override;
    virtual void update(float time);

protected:
    ActionInstant();

private:
    bool _done{};
};

class CallFunc : public ActionInstant {
public:
    using Callback = mstd::function<void()>;

    [[nodiscard]] static CallFunc* create(Callback callback);

    void update(float time) override;

protected:
    explicit CallFunc(Callback callback);

private:
    Callback _callback;
};

class RemoveSelf : public ActionInstant {
public:
    [[nodiscard]] static RemoveSelf* create(bool cleanup = true);

    void update(float time) override;

protected:
    explicit RemoveSelf(bool cleanup);

private:
    bool _cleanup{true};
};

class Sequence : public Action {
public:
    [[nodiscard]] static Sequence* create(const mstd::vector<Action*>& actions);

    ~Sequence() override = default;

    void startWithTarget(Node* target) override;
    void stop() override;
    void step(float dt) override;
    bool isDone() const override;

protected:
    explicit Sequence(const mstd::vector<Action*>& actions);

private:
    mstd::vector<RefPtr<Action>> _actions;
    mstd::size_t _currentIndex{};
};

class Spawn : public Action {
public:
    [[nodiscard]] static Spawn* create(const mstd::vector<Action*>& actions);

    ~Spawn() override = default;

    void startWithTarget(Node* target) override;
    void stop() override;
    void step(float dt) override;
    bool isDone() const override;

protected:
    explicit Spawn(const mstd::vector<Action*>& actions);

private:
    mstd::vector<RefPtr<Action>> _actions;
};

class Repeat : public Action {
public:
    [[nodiscard]] static Repeat* create(Action* action, int times);

    ~Repeat() override = default;

    void startWithTarget(Node* target) override;
    void stop() override;
    void step(float dt) override;
    bool isDone() const override;

protected:
    Repeat(Action* action, int times);

private:
    RefPtr<Action> _innerAction;
    int _times{};
    int _total{};
};

class RepeatForever : public Action {
public:
    [[nodiscard]] static RepeatForever* create(Action* action);

    ~RepeatForever() override = default;

    void startWithTarget(Node* target) override;
    void stop() override;
    void step(float dt) override;
    bool isDone() const override;

protected:
    explicit RepeatForever(Action* action);

private:
    RefPtr<Action> _innerAction;
};

} // namespace zocos
