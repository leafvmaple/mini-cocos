#pragma once

#include "base/ZCStd.h"

namespace zocos {

class Action;
class Node;

class ActionManager {
public:
    void addAction(Action* action, Node* target);

    void removeAction(Action* action);
    void removeActionByTag(int tag, Node* target);
    void removeAllActionsByTag(int tag, Node* target);
    void removeAllActionsFromTarget(Node* target);
    void removeAllActions();

    Action* getActionByTag(int tag, const Node* target) const;
    mstd::size_t getNumberOfRunningActionsInTarget(const Node* target) const;
    mstd::size_t getNumberOfRunningActionsInTargetByTag(const Node* target, int tag) const;

    void pauseTarget(Node* target);
    void resumeTarget(Node* target);
    bool isTargetPaused(const Node* target) const;

    void update(float dt);

    mstd::size_t getRunningActionCount() const;

private:
    struct Entry {
        Node* target = nullptr;
        Action* action = nullptr;
        bool removed = false;
        bool paused = false;
    };

    template <typename Fn>
    void forEachEntry(Fn&& fn) {
        for (auto& entry : _entries) {
            fn(entry);
        }
        for (auto& entry : _pendingEntries) {
            fn(entry);
        }
    }

    template <typename Fn>
    void forEachEntry(Fn&& fn) const {
        for (const auto& entry : _entries) {
            fn(entry);
        }
        for (const auto& entry : _pendingEntries) {
            fn(entry);
        }
    }

    template <typename Pred>
    Entry* findFirstEntry(Pred&& pred) {
        for (auto& entry : _entries) {
            if (pred(entry)) {
                return &entry;
            }
        }
        for (auto& entry : _pendingEntries) {
            if (pred(entry)) {
                return &entry;
            }
        }
        return nullptr;
    }

    template <typename Pred>
    const Entry* findFirstEntry(Pred&& pred) const {
        for (const auto& entry : _entries) {
            if (pred(entry)) {
                return &entry;
            }
        }
        for (const auto& entry : _pendingEntries) {
            if (pred(entry)) {
                return &entry;
            }
        }
        return nullptr;
    }

    void addEntry(Entry entry);
    void mergePendingEntries();
    void compactEntries();
    void compactVector(mstd::vector<Entry>& entries);
    void releaseEntry(Entry& entry);

    bool _updating = false;
    bool _compacting = false;
    mstd::vector<Entry> _entries;
    mstd::vector<Entry> _pendingEntries;
};

} // namespace zocos
