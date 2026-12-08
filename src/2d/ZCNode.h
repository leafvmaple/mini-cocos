#pragma once

#include "base/ZCRef.h"
#include "base/ZCRenderCommand.h"
#include "math/ZCMath.h"
#include "base/ZCStd.h"

namespace zocos {

class Renderer;
class Action;

class Node : public Ref {
public:
    using ScheduleCallback = mstd::function<void(float)>;
    static constexpr int RepeatForever = -1;

    [[nodiscard]] static Node* create();

    ~Node() override;

    virtual bool init() { return true; }

    void setPosition(const Vec2& p) {
        _position = p;
        _transformDirty = true;
    }
    void setPosition(float x, float y) {
        _position = {x, y};
        _transformDirty = true;
    }
    const Vec2& getPosition() const noexcept { return _position; }

    void setScale(float s) {
        _scale = {s, s};
        _transformDirty = true;
    }
    void setScale(const Vec2& s) {
        _scale = s;
        _transformDirty = true;
    }
    const Vec2& getScale() const noexcept { return _scale; }

    void setRotation(float degrees) {
        _rotation = degrees;
        _transformDirty = true;
    }
    float getRotation() const noexcept { return _rotation; }

    void setAnchorPoint(const Vec2& a) {
        _anchorPoint = a;
        _transformDirty = true;
    }
    const Vec2& getAnchorPoint() const noexcept { return _anchorPoint; }

    void setContentSize(const Size& s) {
        _contentSize = s;
        _transformDirty = true;
    }
    const Size& getContentSize() const noexcept { return _contentSize; }

    void setVisible(bool v) noexcept { _visible = v; }
    bool isVisible() const noexcept { return _visible; }
    bool isVisibleInHierarchy() const noexcept {
        for (const Node* node = this; node; node = node->_parent) {
            if (!node->_visible) {
                return false;
            }
        }
        return true;
    }

    void setOpacity(float opacity);
    float getOpacity() const noexcept { return _opacity; }
    float getDisplayedOpacity() const noexcept { return _displayedOpacity; }
    void setCascadeOpacityEnabled(bool enabled);
    bool isCascadeOpacityEnabled() const noexcept { return _cascadeOpacityEnabled; }
    void updateDisplayedOpacity(float parentOpacity);

    void setColor(const Color4B& color);
    const Color4B& getColor() const noexcept { return _color; }
    const Color4B& getDisplayedColor() const noexcept { return _displayedColor; }
    void setCascadeColorEnabled(bool enabled);
    bool isCascadeColorEnabled() const noexcept { return _cascadeColorEnabled; }
    void updateDisplayedColor(const Color4B& parentColor);

    void setTag(int t) noexcept { _tag = t; }
    int getTag() const noexcept { return _tag; }

    void setLocalZOrder(int localZOrder);
    int getLocalZOrder() const noexcept { return _localZOrder; }

    virtual void setGlobalZOrder(int globalZOrder);
    int getGlobalZOrder() const noexcept { return _globalZOrder; }

    virtual void setRenderLayer(RenderLayer layer);
    RenderLayer getRenderLayer() const noexcept { return _renderLayer; }

    [[nodiscard]] RenderSortKey getRenderSortKey(mstd::uint32_t material = 0) const noexcept {
        return makeRenderSortKey(_renderLayer, encodeGlobalZOrder(_globalZOrder), material);
    }

    bool isRunning() const noexcept { return _running; }
    bool isTransitionFinished() const noexcept { return _transitionFinished; }
    bool isPaused() const noexcept { return _paused; }

    void pause();
    void resume();

    virtual void onEnter();
    virtual void onEnterTransitionDidFinish();
    virtual void onExitTransitionDidStart();
    virtual void onExit();
    virtual void cleanup();

    void scheduleUpdate(int priority = 0);
    void unscheduleUpdate();
    void schedule(const mstd::string& key, ScheduleCallback callback, float interval = 0.f,
                  int repeat = RepeatForever, float delay = 0.f, int priority = 0);
    void scheduleOnce(const mstd::string& key, ScheduleCallback callback, float delay = 0.f,
                      int priority = 0);
    void unschedule(const mstd::string& key);
    void unscheduleAllCallbacks();

    Action* runAction(Action* action);
    void stopAction(Action* action);
    void stopActionByTag(int tag);
    void stopAllActionsByTag(int tag);
    void stopAllActions();
    Action* getActionByTag(int tag) const;
    mstd::size_t getNumberOfRunningActions() const;
    mstd::size_t getNumberOfRunningActionsByTag(int tag) const;

    void addChild(Node* child);
    void addChild(Node* child, int localZOrder);
    void addChild(Node* child, int localZOrder, int tag);
    void reorderChild(Node* child, int localZOrder);
    Node* getChildByTag(int tag) const;
    void removeChild(Node* child, bool cleanup = true);
    void removeChildByTag(int tag, bool cleanup = true);
    void removeAllChildren();
    void removeAllChildrenWithCleanup(bool cleanup);
    void removeFromParent();
    void removeFromParentAndCleanup(bool cleanup);
    const mstd::vector<Node*>& getChildren() const noexcept { return _children; }
    void sortAllChildren();

    Node* getParent() const noexcept { return _parent; }
    [[nodiscard]] const Mat4& getNodeToParentTransform() const {
        if (_transformDirty) {
            _localMatrix =
                zcNodeLocalMatrix(_position, _scale, _rotation, _anchorPoint, _contentSize);
            _transformDirty = false;
        }
        return _localMatrix;
    }
    [[nodiscard]] Mat4 getNodeToWorldTransform() const;
    [[nodiscard]] Vec2 convertToWorldSpace(const Vec2& nodePoint) const;
    [[nodiscard]] bool convertToNodeSpace(const Vec2& worldPoint, Vec2& nodePoint) const;

    // Returns true if `worldPoint` lies within this node's clipping region
    // (unclipped nodes always return true).
    virtual bool containsClippedWorldPoint(const Vec2& /*worldPoint*/) const { return true; }
    [[nodiscard]] bool isPointInsideClippingAncestors(const Vec2& worldPoint) const;

    virtual void update(float /*dt*/) {}

    void updateTree(float dt);

    virtual void visit(Renderer& renderer, const Mat4& parentWorld);

protected:
    Node() = default;

    virtual void draw(Renderer& /*renderer*/, const Mat4& /*world*/) {}

    Node* _parent{};
    mstd::vector<Node*> _children;

    bool _running{};
    bool _transitionFinished{};
    bool _paused{};

    Vec2 _position{};
    Vec2 _scale{1.f, 1.f};
    float _rotation{};
    Vec2 _anchorPoint{0.5f, 0.5f};
    Size _contentSize{};
    bool _visible{true};
    float _opacity{1.f};
    float _displayedOpacity{1.f};
    bool _cascadeOpacityEnabled{true};
    Color4B _color{};
    Color4B _displayedColor{};
    bool _cascadeColorEnabled{true};
    int _tag{-1};
    int _localZOrder{};
    int _globalZOrder{};
    RenderLayer _renderLayer{kDefaultRenderLayer};
    mstd::size_t _orderOfArrival{};
    bool _reorderChildDirty{};

    // Lazily rebuilt node-to-parent transform. The setters above mark it dirty;
    // getNodeToParentTransform() recomputes only when something actually moved.
    mutable Mat4 _localMatrix{Mat4::identity()};
    mutable bool _transformDirty{true};

private:
    void detachChild(Node* child, bool cleanup);
};

} // namespace zocos
