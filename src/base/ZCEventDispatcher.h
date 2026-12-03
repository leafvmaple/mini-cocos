#pragma once

#include "base/ZCEvent.h"
#include "base/ZCEventListener.h"
#include "base/ZCRefPtr.h"

#include "base/ZCStd.h"

namespace zocos {

class Node;

class EventDispatcher {
public:
    using ListenerHandle = mstd::uint64_t;

    EventDispatcher() = default;
    ~EventDispatcher() = default;

    EventDispatcher(const EventDispatcher&) = delete;
    EventDispatcher& operator=(const EventDispatcher&) = delete;
    EventDispatcher(EventDispatcher&&) = delete;
    EventDispatcher& operator=(EventDispatcher&&) = delete;

    ListenerHandle addEventListenerWithNodePriority(EventListener* listener, Node* node);
    ListenerHandle addEventListenerWithFixedPriority(EventListener* listener, int fixedPriority);
    void removeEventListener(ListenerHandle handle);
    void removeEventListenersForTarget(Node* target);
    void removeAllEventListeners();

    void dispatchEvent(Event& event);
    void setDirtyForNode(Node* node);
    void setSceneGraphRoot(Node* root) {
        _sceneGraphRoot = root;
        for (auto& [_, listeners] : _listenerMap) {
            listeners.sceneGraph().dirty = true;
        }
    }

    mstd::size_t getListenerCount() const;

private:
    struct ListenerEntry {
        ListenerHandle handle{};
        Node* target{};
        RefPtr<EventListener> listener;
        int priority{};
        bool removed{};
    };

    using ListenerVector = mstd::vector<ListenerEntry>;

    struct ListenerBucket {
        ListenerVector entries;
        bool dirty{};

        bool empty() const { return entries.empty(); }
    };

    enum class BucketIndex : mstd::size_t {
        BeforeNode = 0,
        SceneGraph = 1,
        AfterNode = 2,
    };

    static constexpr mstd::size_t toBucketIndex(BucketIndex index) noexcept {
        return static_cast<mstd::size_t>(index);
    }

    struct EventListenerVector {
        mstd::array<ListenerBucket, 3> buckets;

        ListenerBucket& beforeNode() { return buckets[toBucketIndex(BucketIndex::BeforeNode)]; }
        ListenerBucket& sceneGraph() { return buckets[toBucketIndex(BucketIndex::SceneGraph)]; }
        ListenerBucket& afterNode() { return buckets[toBucketIndex(BucketIndex::AfterNode)]; }

        bool empty() const {
            return buckets[toBucketIndex(BucketIndex::BeforeNode)].empty() &&
                   buckets[toBucketIndex(BucketIndex::SceneGraph)].empty() &&
                   buckets[toBucketIndex(BucketIndex::AfterNode)].empty();
        }
    };

    using ListenerCondition = mstd::function<bool(const ListenerEntry&)>;
    using ListenerEvent = mstd::function<bool(ListenerEntry&)>;

    void addEventListenerInternal(ListenerEntry entry);
    void forceAddEventListener(ListenerEntry entry);
    void removeEventListenersIf(const ListenerCondition& condition);
    void updateListeners();
    void sortEventListeners(EventListenerVector& listeners);
    void visitTarget(Node* node);
    void dispatchTouchEvent(EventTouch& event);
    bool dispatchEventToListeners(EventListenerVector& listeners, const ListenerEvent& onEvent);
    bool cleanRemovedListenersInVector(ListenerVector& listeners);
    void cleanToRemovedListeners();

    static int getListenerID(EventListener::Type type);
    static int getListenerID(Event::Type type);
    bool isDispatching() const { return _inDispatch > 0; }

    ListenerHandle _nextListenerHandle{1};
    int _inDispatch{};
    mstd::unordered_map<int, EventListenerVector> _listenerMap;
    mstd::unordered_map<Node*, mstd::size_t> _nodePriorityMap;
    mstd::size_t _nodePriorityIndex{};
    ListenerVector _toAddedListeners;
    Node* _sceneGraphRoot{};
};

} // namespace zocos
