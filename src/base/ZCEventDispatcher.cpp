#include "base/ZCEventDispatcher.h"

#include "2d/ZCNode.h"

#include "base/ZCStd.h"

namespace zocos {

int EventDispatcher::getListenerID(EventListener::Type type) { return static_cast<int>(type); }

int EventDispatcher::getListenerID(Event::Type type) {
    switch (type) {
    case Event::Type::Keyboard:
        return getListenerID(EventListener::Type::Keyboard);
    case Event::Type::Mouse:
        return getListenerID(EventListener::Type::Mouse);
    case Event::Type::Touch:
        return getListenerID(EventListener::Type::TouchOneByOne);
    default:
        break;
    }
    return -1;
}

EventDispatcher::ListenerHandle
EventDispatcher::addEventListenerWithNodePriority(EventListener* listener, Node* node) {
    if (!listener || !node || !listener->hasCallbacks()) {
        return 0;
    }

    listener->retain();
    const ListenerHandle handle = _nextListenerHandle++;
    addEventListenerInternal({handle, node, listener, /*priority=*/0, /*removed=*/false});
    return handle;
}

EventDispatcher::ListenerHandle
EventDispatcher::addEventListenerWithFixedPriority(EventListener* listener, int fixedPriority) {
    if (!listener || fixedPriority == 0 || !listener->hasCallbacks()) {
        return 0;
    }

    listener->retain();
    const ListenerHandle handle = _nextListenerHandle++;
    addEventListenerInternal({handle, nullptr, listener, fixedPriority, /*removed=*/false});
    return handle;
}

void EventDispatcher::removeEventListener(ListenerHandle handle) {
    removeEventListenersIf([handle](const ListenerEntry& entry) { return entry.handle == handle; });
}

void EventDispatcher::removeEventListenersForTarget(Node* target) {
    removeEventListenersIf([target](const ListenerEntry& entry) { return entry.target == target; });
}

void EventDispatcher::removeEventListenersIf(const ListenerCondition& condition) {
    auto markInVector = [&condition](ListenerVector& entries) {
        for (auto& entry : entries) {
            if (condition(entry)) {
                entry.removed = true;
            }
        }
    };

    auto eraseInVector = [this, &condition](ListenerVector& entries) {
        bool changed = false;
        for (auto it = entries.begin(); it != entries.end();) {
            if (condition(*it)) {
                releaseListenerEntry(*it);
                it = entries.erase(it);
                changed = true;
            } else {
                ++it;
            }
        }

        return changed;
    };

    if (isDispatching()) {
        for (auto& [_, listeners] : _listenerMap) {
            for (auto& bucket : listeners.buckets) {
                markInVector(bucket.entries);
            }
        }

        markInVector(_toAddedListeners);
        return;
    }

    for (auto it = _listenerMap.begin(); it != _listenerMap.end();) {
        auto& listeners = it->second;
        for (auto& bucket : listeners.buckets) {
            if (eraseInVector(bucket.entries)) {
                bucket.dirty = true;
            }
        }

        if (listeners.empty()) {
            it = _listenerMap.erase(it);
        } else {
            ++it;
        }
    }

    eraseInVector(_toAddedListeners);
}

void EventDispatcher::removeAllEventListeners() {
    if (isDispatching()) {
        for (auto& [_, listeners] : _listenerMap) {
            for (auto& bucket : listeners.buckets) {
                for (auto& listener : bucket.entries) {
                    listener.removed = true;
                }
            }
        }

        for (auto& listener : _toAddedListeners) {
            listener.removed = true;
        }
        return;
    }

    for (auto& [_, listeners] : _listenerMap) {
        for (auto& bucket : listeners.buckets) {
            for (auto& listener : bucket.entries) {
                releaseListenerEntry(listener);
            }
        }
    }

    for (auto& listener : _toAddedListeners) {
        releaseListenerEntry(listener);
    }

    _listenerMap.clear();
    _toAddedListeners.clear();
}

void EventDispatcher::dispatchEvent(Event& event) {
    if (!isDispatching()) {
        updateListeners();
    }

    if (event.getType() == Event::Type::Touch) {
        dispatchTouchEvent(static_cast<EventTouch&>(event));
        return;
    }

    const int eventTypeKey = getListenerID(event.getType());
    if (eventTypeKey < 0) {
        return;
    }

    auto iter = _listenerMap.find(eventTypeKey);
    if (iter == _listenerMap.end() || iter->second.empty()) {
        return;
    }

    auto& listeners = iter->second;
    sortEventListeners(listeners);

    event.resetForDispatch();
    ++_inDispatch;

    dispatchEventToListeners(listeners, [&event](ListenerEntry& listenerEntry) {
        event.setCurrentTarget(listenerEntry.target);
        listenerEntry.listener->dispatchEvent(event);
        return event.isStopped();
    });

    --_inDispatch;
    event.setCurrentTarget(nullptr);

    if (!isDispatching()) {
        updateListeners();
    }
}

void EventDispatcher::setDirtyForNode(Node* node) {
    if (!node) {
        return;
    }

    for (auto& [_, listeners] : _listenerMap) {
        listeners.sceneGraph().dirty = true;
    }
}

void EventDispatcher::dispatchTouchEvent(EventTouch& event) {
    const int eventTypeKey = getListenerID(EventListener::Type::TouchOneByOne);
    auto iter = _listenerMap.find(eventTypeKey);
    if (iter == _listenerMap.end() || iter->second.empty()) {
        return;
    }

    auto& listeners = iter->second;
    sortEventListeners(listeners);

    event.resetForDispatch();
    ++_inDispatch;

    for (Touch* touch : event.getTouches()) {
        if (!touch) {
            continue;
        }

        auto onTouchEvent = [&event, touch](ListenerEntry& entry) -> bool {
            auto* listener = static_cast<EventListenerTouchOneByOne*>(entry.listener);
            event.setCurrentTarget(entry.target);

            const int touchId = touch->getID();
            bool claimed = false;
            if (event.getEventCode() == EventTouch::EventCode::BEGAN) {
                listener->unclaimTouch(touchId);
                if (listener->onTouchBegan) {
                    claimed = listener->onTouchBegan(*touch, event);
                    if (claimed && !entry.removed) {
                        listener->claimTouch(touchId);
                    }
                }
            } else if (listener->hasClaimedTouch(touchId)) {
                claimed = true;
                switch (event.getEventCode()) {
                case EventTouch::EventCode::MOVED:
                    if (listener->onTouchMoved) {
                        listener->onTouchMoved(*touch, event);
                    }
                    break;
                case EventTouch::EventCode::ENDED:
                    if (listener->onTouchEnded) {
                        listener->onTouchEnded(*touch, event);
                    }
                    listener->unclaimTouch(touchId);
                    break;
                case EventTouch::EventCode::CANCELLED:
                    if (listener->onTouchCancelled) {
                        listener->onTouchCancelled(*touch, event);
                    }
                    listener->unclaimTouch(touchId);
                    break;
                case EventTouch::EventCode::BEGAN:
                    break;
                }
            }

            if (event.isStopped()) {
                return true;
            }
            return claimed && !entry.removed && listener->isSwallowTouches();
        };

        dispatchEventToListeners(listeners, onTouchEvent);
        if (event.isStopped()) {
            break;
        }
    }

    --_inDispatch;
    event.setCurrentTarget(nullptr);

    if (!isDispatching()) {
        updateListeners();
    }
}

mstd::size_t EventDispatcher::getListenerCount() const {
    mstd::size_t count = 0;
    for (const auto& [_, listeners] : _listenerMap) {
        for (const auto& bucket : listeners.buckets) {
            for (const auto& listener : bucket.entries) {
                if (!listener.removed && listener.listener &&
                    (listener.priority != 0 || listener.target)) {
                    ++count;
                }
            }
        }
    }

    for (const auto& listener : _toAddedListeners) {
        if (!listener.removed && listener.listener) {
            if (listener.priority == 0) {
                if (listener.target) {
                    ++count;
                }
            } else {
                ++count;
            }
        }
    }

    return count;
}

void EventDispatcher::addEventListenerInternal(ListenerEntry entry) {
    if (isDispatching()) {
        _toAddedListeners.push_back(entry);
        return;
    }

    forceAddEventListener(entry);
}

void EventDispatcher::forceAddEventListener(ListenerEntry entry) {
    if (!entry.listener) {
        return;
    }

    auto& listeners = _listenerMap[getListenerID(entry.listener->getType())];
    ListenerBucket& bucket = entry.priority < 0    ? listeners.beforeNode()
                             : entry.priority == 0 ? listeners.sceneGraph()
                                                   : listeners.afterNode();
    bucket.entries.push_back(entry);
    bucket.dirty = true;
}

void EventDispatcher::updateListeners() {
    if (isDispatching()) {
        return;
    }

    if (!_toAddedListeners.empty()) {
        for (auto& listener : _toAddedListeners) {
            const bool sceneGraphValid = (listener.priority != 0) || (listener.target != nullptr);
            if (!listener.removed && listener.listener && sceneGraphValid) {
                forceAddEventListener(listener);
            } else {
                releaseListenerEntry(listener);
            }
        }

        _toAddedListeners.clear();
    }

    cleanToRemovedListeners();
}

void EventDispatcher::sortEventListeners(EventListenerVector& listeners) {
    auto sortByPriority = [](ListenerBucket& bucket) {
        if (!bucket.dirty) {
            return;
        }
        mstd::stable_sort(bucket.entries.begin(), bucket.entries.end(),
                          [](const ListenerEntry& a, const ListenerEntry& b) {
                              return a.priority < b.priority;
                          });
        bucket.dirty = false;
    };

    sortByPriority(listeners.beforeNode());
    sortByPriority(listeners.afterNode());

    auto& sceneGraph = listeners.sceneGraph();
    if (sceneGraph.dirty) {
        _nodePriorityMap.clear();
        _nodePriorityIndex = 0;

        Node* rootNode = _sceneGraphRoot;
        if (rootNode) {
            visitTarget(rootNode);
        }

        mstd::stable_sort(sceneGraph.entries.begin(), sceneGraph.entries.end(),
                          [this](const ListenerEntry& a, const ListenerEntry& b) {
                              if (!a.target || !b.target) {
                                  return a.target != nullptr;
                              }
                              if (a.target->getRenderLayer() != b.target->getRenderLayer()) {
                                  return a.target->getRenderLayer() > b.target->getRenderLayer();
                              }
                              if (a.target->getGlobalZOrder() != b.target->getGlobalZOrder()) {
                                  return a.target->getGlobalZOrder() > b.target->getGlobalZOrder();
                              }
                              return _nodePriorityMap[a.target] > _nodePriorityMap[b.target];
                          });

        sceneGraph.dirty = false;
    }
}

void EventDispatcher::visitTarget(Node* node) {
    node->sortAllChildren();

    const auto& children = node->getChildren();
    bool nodeVisited = false;
    for (Node* child : children) {
        if (child) {
            if (!nodeVisited && child->getLocalZOrder() >= 0) {
                _nodePriorityMap[node] = ++_nodePriorityIndex;
                nodeVisited = true;
            }
            visitTarget(child);
        }
    }

    if (!nodeVisited) {
        _nodePriorityMap[node] = ++_nodePriorityIndex;
    }
}

bool EventDispatcher::dispatchEventToListeners(EventListenerVector& listeners,
                                               const ListenerEvent& onEvent) {
    auto dispatchList = [&onEvent](ListenerVector& entries, bool nodePriority) {
        for (auto& listenerEntry : entries) {
            if (listenerEntry.removed || !listenerEntry.listener) {
                continue;
            }

            if (nodePriority) {
                if (!listenerEntry.target || !listenerEntry.target->isRunning() ||
                    listenerEntry.target->isPaused()) {
                    continue;
                }
            }

            if (!listenerEntry.listener->isEnabled()) {
                continue;
            }

            if (onEvent(listenerEntry)) {
                return true;
            }
        }

        return false;
    };

    return dispatchList(listeners.beforeNode().entries, false) ||
           dispatchList(listeners.sceneGraph().entries, true) ||
           dispatchList(listeners.afterNode().entries, false);
}

bool EventDispatcher::cleanRemovedListenersInVector(ListenerVector& listeners) {
    bool changed = false;
    for (auto it = listeners.begin(); it != listeners.end();) {
        if (it->removed || !it->listener || (it->priority == 0 && !it->target)) {
            releaseListenerEntry(*it);
            it = listeners.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    return changed;
}

void EventDispatcher::cleanToRemovedListeners() {
    for (auto it = _listenerMap.begin(); it != _listenerMap.end();) {
        auto& listeners = it->second;
        for (auto& bucket : listeners.buckets) {
            if (cleanRemovedListenersInVector(bucket.entries)) {
                bucket.dirty = true;
            }
        }

        if (listeners.empty()) {
            it = _listenerMap.erase(it);
        } else {
            ++it;
        }
    }
}

void EventDispatcher::releaseListenerEntry(ListenerEntry& entry) {
    if (entry.listener) {
        entry.listener->release();
        entry.listener = nullptr;
    }
}

} // namespace zocos
