#include "2d/ZCNode.h"

#include "base/ZCActionManager.h"
#include "base/ZCDirector.h"
#include "base/ZCRenderer.h"

#include "base/ZCStd.h"

namespace zocos {

namespace {
mstd::size_t sGlobalOrderOfArrival = 1;
constexpr const char* kNodeUpdateScheduleKey = "__zocos_node_update__";

template <typename Fn>
void forEachChildSafe(const mstd::vector<Node*>& children, const Node* expectedParent, Fn&& fn) {
    if (children.empty()) {
        return;
    }

    mstd::vector<Node*> snapshot = children;
    for (Node* child : snapshot) {
        if (child) {
            child->retain();
        }
    }
    for (Node* child : snapshot) {
        if (child && child->getParent() == expectedParent) {
            fn(child);
        }
    }
    for (Node* child : snapshot) {
        if (child) {
            child->release();
        }
    }
}
} // namespace

Node* Node::create() {
    auto* node = new (mstd::nothrow) Node();
    if (node && node->init()) {
        node->autorelease();
        return node;
    }
    delete node;
    return nullptr;
}

Node::~Node() {
    Director::getInstance().getEventDispatcher().removeEventListenersForTarget(this);
    stopAllActions();
    unscheduleAllCallbacks();
    removeAllChildren();
}

void Node::onEnter() {
    if (_running) {
        return;
    }
    _running = true;
    _transitionFinished = false;
    resume();
    forEachChildSafe(_children, this, [](Node* child) { child->onEnter(); });
}

void Node::onEnterTransitionDidFinish() {
    if (!_running) {
        return;
    }
    _transitionFinished = true;
    forEachChildSafe(_children, this, [](Node* child) { child->onEnterTransitionDidFinish(); });
}

void Node::onExitTransitionDidStart() {
    if (!_running) {
        return;
    }
    _transitionFinished = false;
    forEachChildSafe(_children, this, [](Node* child) { child->onExitTransitionDidStart(); });
}

void Node::onExit() {
    if (!_running) {
        return;
    }
    forEachChildSafe(_children, this, [](Node* child) { child->onExit(); });
    pause();
    _running = false;
    _transitionFinished = false;
}

void Node::cleanup() {
    stopAllActions();
    unscheduleAllCallbacks();
    forEachChildSafe(_children, this, [](Node* child) { child->cleanup(); });
}

void Node::scheduleUpdate(int priority) {
    schedule(
        kNodeUpdateScheduleKey, [this](float dt) { update(dt); }, 0.f, RepeatForever, 0.f, priority);
}

void Node::unscheduleUpdate() { unschedule(kNodeUpdateScheduleKey); }

void Node::schedule(const mstd::string& key, ScheduleCallback callback, float interval, int repeat,
                    float delay, int priority) {
    Director::getInstance().getScheduler().schedule(this, key, mstd::move(callback), interval,
                                                    repeat, delay, priority);
}

void Node::scheduleOnce(const mstd::string& key, ScheduleCallback callback, float delay,
                        int priority) {
    Director::getInstance().getScheduler().scheduleOnce(this, key, mstd::move(callback), delay,
                                                        priority);
}

void Node::unschedule(const mstd::string& key) {
    Director::getInstance().getScheduler().unschedule(this, key);
}

void Node::unscheduleAllCallbacks() {
    Director::getInstance().getScheduler().unscheduleAllForTarget(this);
}

void Node::pause() {
    _paused = true;
    Director::getInstance().getScheduler().pauseTarget(this);
    Director::getInstance().getActionManager().pauseTarget(this);
}

void Node::resume() {
    _paused = false;
    Director::getInstance().getScheduler().resumeTarget(this);
    Director::getInstance().getActionManager().resumeTarget(this);
}

Action* Node::runAction(Action* action) {
    Director::getInstance().getActionManager().addAction(action, this);
    return action;
}

void Node::stopAction(Action* action) {
    Director::getInstance().getActionManager().removeAction(action);
}

void Node::stopActionByTag(int tag) {
    Director::getInstance().getActionManager().removeActionByTag(tag, this);
}

void Node::stopAllActionsByTag(int tag) {
    Director::getInstance().getActionManager().removeAllActionsByTag(tag, this);
}

void Node::stopAllActions() {
    Director::getInstance().getActionManager().removeAllActionsFromTarget(this);
}

Action* Node::getActionByTag(int tag) const {
    return Director::getInstance().getActionManager().getActionByTag(tag, this);
}

mstd::size_t Node::getNumberOfRunningActions() const {
    return Director::getInstance().getActionManager().getNumberOfRunningActionsInTarget(this);
}

mstd::size_t Node::getNumberOfRunningActionsByTag(int tag) const {
    return Director::getInstance().getActionManager().getNumberOfRunningActionsInTargetByTag(this,
                                                                                             tag);
}

void Node::setOpacity(float opacity) {
    _opacity = mstd::clamp(opacity, 0.f, 1.f);
    const float parentOpacity =
        (_parent && _parent->_cascadeOpacityEnabled) ? _parent->_displayedOpacity : 1.f;
    updateDisplayedOpacity(parentOpacity);
}

void Node::setCascadeOpacityEnabled(bool enabled) {
    if (_cascadeOpacityEnabled == enabled) {
        return;
    }
    _cascadeOpacityEnabled = enabled;
    const float childParentOpacity = _cascadeOpacityEnabled ? _displayedOpacity : 1.f;
    for (Node* child : _children) {
        if (child) {
            child->updateDisplayedOpacity(childParentOpacity);
        }
    }
}

void Node::updateDisplayedOpacity(float parentOpacity) {
    _displayedOpacity = mstd::clamp(_opacity * parentOpacity, 0.f, 1.f);
    const float childParentOpacity = _cascadeOpacityEnabled ? _displayedOpacity : 1.f;
    for (Node* child : _children) {
        if (child) {
            child->updateDisplayedOpacity(childParentOpacity);
        }
    }
}

void Node::setColor(const Color4B& color) {
    _color = {color.r, color.g, color.b, 255};
    const Color4B parentColor =
        (_parent && _parent->_cascadeColorEnabled) ? _parent->_displayedColor : Color4B{};
    updateDisplayedColor(parentColor);
}

void Node::setCascadeColorEnabled(bool enabled) {
    if (_cascadeColorEnabled == enabled) {
        return;
    }
    _cascadeColorEnabled = enabled;
    const Color4B childParentColor = _cascadeColorEnabled ? _displayedColor : Color4B{};
    for (Node* child : _children) {
        if (child) {
            child->updateDisplayedColor(childParentColor);
        }
    }
}

void Node::updateDisplayedColor(const Color4B& parentColor) {
    _displayedColor = modulateColorRGB(_color, parentColor);
    const Color4B childParentColor = _cascadeColorEnabled ? _displayedColor : Color4B{};
    for (Node* child : _children) {
        if (child) {
            child->updateDisplayedColor(childParentColor);
        }
    }
}

void Node::setLocalZOrder(int localZOrder) {
    if (_localZOrder == localZOrder) {
        return;
    }

    if (_parent) {
        _parent->reorderChild(this, localZOrder);
    } else {
        _localZOrder = localZOrder;
    }
}

void Node::setGlobalZOrder(int globalZOrder) {
    if (_globalZOrder == globalZOrder) {
        return;
    }

    _globalZOrder = globalZOrder;
    Director::getInstance().getEventDispatcher().setDirtyForNode(this);
}

void Node::setRenderLayer(RenderLayer layer) {
    if (_renderLayer == layer) {
        return;
    }

    _renderLayer = layer;
    Director::getInstance().getEventDispatcher().setDirtyForNode(this);
}

void Node::sortAllChildren() {
    if (!_reorderChildDirty) {
        return;
    }

    mstd::stable_sort(_children.begin(), _children.end(), [](const Node* a, const Node* b) {
        if (a->_localZOrder != b->_localZOrder) {
            return a->_localZOrder < b->_localZOrder;
        }
        return a->_orderOfArrival < b->_orderOfArrival;
    });

    _reorderChildDirty = false;
}

void Node::addChild(Node* child) {
    if (!child) {
        return;
    }
    addChild(child, child->_localZOrder);
}

void Node::addChild(Node* child, int localZOrder) {
    if (!child || child == this) {
        return;
    }

    // Retain upfront both to keep child alive while detaching from any old parent
    // and to transfer ownership into this node's _children list.
    child->retain();
    if (child->_parent) {
        child->_parent->removeChild(child, false);
    }

    child->_parent = this;
    child->_localZOrder = localZOrder;
    child->_orderOfArrival = sGlobalOrderOfArrival++;
    child->updateDisplayedOpacity(_cascadeOpacityEnabled ? _displayedOpacity : 1.f);
    child->updateDisplayedColor(_cascadeColorEnabled ? _displayedColor : Color4B{});
    _children.push_back(child);
    _reorderChildDirty = true;
    Director::getInstance().getEventDispatcher().setDirtyForNode(child);

    if (_running) {
        child->onEnter();
        if (_transitionFinished) {
            child->onEnterTransitionDidFinish();
        }
    }
}

void Node::addChild(Node* child, int localZOrder, int tag) {
    if (!child || child == this) {
        return;
    }
    child->_tag = tag;
    addChild(child, localZOrder);
}

void Node::reorderChild(Node* child, int localZOrder) {
    assert(child && "Child must not be null.");
    assert(child && child->_parent == this && "Child must belong to this node.");
    if (!child || child->_parent != this) {
        return;
    }

    child->_localZOrder = localZOrder;
    child->_orderOfArrival = sGlobalOrderOfArrival++;
    _reorderChildDirty = true;
    Director::getInstance().getEventDispatcher().setDirtyForNode(child);
}

Node* Node::getChildByTag(int tag) const {
    for (auto* child : _children) {
        if (child->_tag == tag) {
            return child;
        }
    }
    return nullptr;
}

void Node::detachChild(Node* child, bool cleanup) {
    if (child->_parent == this) {
        if (_running && child->isRunning()) {
            child->onExitTransitionDidStart();
            child->onExit();
        }
        if (cleanup && child->_parent == this) {
            child->cleanup();
        }
        if (child->_parent == this) {
            child->_parent = nullptr;
            child->updateDisplayedOpacity(1.f);
            child->updateDisplayedColor(Color4B{});
        }
    }
    child->release();
}

void Node::removeChild(Node* child, bool cleanup) {
    if (!child || child->_parent != this) {
        return;
    }

    auto it = mstd::find(_children.begin(), _children.end(), child);
    if (it == _children.end()) {
        return;
    }

    _children.erase(it);
    Director::getInstance().getEventDispatcher().setDirtyForNode(this);
    detachChild(child, cleanup);
}

void Node::removeChildByTag(int tag, bool cleanup) {
    if (Node* child = getChildByTag(tag)) {
        removeChild(child, cleanup);
    }
}

void Node::removeAllChildren() { removeAllChildrenWithCleanup(true); }

void Node::removeAllChildrenWithCleanup(bool cleanup) {
    if (_children.empty()) {
        return;
    }
    mstd::vector<Node*> children = mstd::move(_children);
    _children.clear();
    Director::getInstance().getEventDispatcher().setDirtyForNode(this);
    for (auto* child : children) {
        detachChild(child, cleanup);
    }
}

void Node::removeFromParent() { removeFromParentAndCleanup(true); }

void Node::removeFromParentAndCleanup(bool cleanup) {
    if (_parent) {
        _parent->removeChild(this, cleanup);
    }
}

Mat4 Node::getNodeToWorldTransform() const {
    Mat4 transform = getNodeToParentTransform();
    for (const Node* parent = _parent; parent; parent = parent->_parent) {
        transform = parent->getNodeToParentTransform() * transform;
    }
    return transform;
}

Vec2 Node::convertToWorldSpace(const Vec2& nodePoint) const {
    return getNodeToWorldTransform().transformPoint(nodePoint);
}

bool Node::convertToNodeSpace(const Vec2& worldPoint, Vec2& nodePoint) const {
    Mat4 worldToNode;
    if (!getNodeToWorldTransform().getAffineInverse2D(worldToNode)) {
        return false;
    }
    nodePoint = worldToNode.transformPoint(worldPoint);
    return true;
}

bool Node::isPointInsideClippingAncestors(const Vec2& worldPoint) const {
    for (const Node* ancestor = _parent; ancestor; ancestor = ancestor->_parent) {
        if (!ancestor->containsClippedWorldPoint(worldPoint)) {
            return false;
        }
    }
    return true;
}

void Node::updateTree(float dt) {
    if (!_paused) {
        update(dt);
    }

    forEachChildSafe(_children, this, [dt](Node* child) { child->updateTree(dt); });
}

void Node::visit(Renderer& renderer, const Mat4& parentWorld) {
    if (!_visible) {
        return;
    }

    sortAllChildren();

    const Mat4 world = parentWorld * getNodeToParentTransform();
    mstd::size_t childIndex = 0;
    for (; childIndex < _children.size(); ++childIndex) {
        Node* child = _children[childIndex];
        if (child->_localZOrder >= 0) {
            break;
        }
        child->visit(renderer, world);
    }

    draw(renderer, world);

    for (; childIndex < _children.size(); ++childIndex) {
        _children[childIndex]->visit(renderer, world);
    }
}

} // namespace zocos
