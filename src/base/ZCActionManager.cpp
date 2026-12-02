#include "base/ZCActionManager.h"

#include "2d/ZCNode.h"
#include "base/ZCAction.h"

#include "base/ZCStd.h"

namespace zocos {

void ActionManager::addAction(Action* action, Node* target) {
    if (!action || !target) {
        return;
    }

    Entry entry;
    entry.target = target;
    entry.action = action;
    entry.removed = false;
    entry.paused = isTargetPaused(target);

    entry.target->retain();
    entry.action->retain();
    entry.action->startWithTarget(entry.target);

    addEntry(mstd::move(entry));
}

void ActionManager::removeAction(Action* action) {
    forEachEntry([action](Entry& entry) {
        if (entry.action == action) {
            entry.removed = true;
        }
    });

    if (!_updating && !_compacting) {
        compactEntries();
    }
}

void ActionManager::removeActionByTag(int tag, Node* target) {
    if (tag == Action::InvalidTag || !target) {
        return;
    }

    if (Entry* match = findFirstEntry([tag, target](const Entry& entry) {
            return !entry.removed && entry.target == target && entry.action &&
                   entry.action->getTag() == tag;
        })) {
        match->removed = true;
    }

    if (!_updating && !_compacting) {
        compactEntries();
    }
}

void ActionManager::removeAllActionsByTag(int tag, Node* target) {
    if (tag == Action::InvalidTag || !target) {
        return;
    }

    forEachEntry([tag, target](Entry& entry) {
        if (!entry.removed && entry.target == target && entry.action &&
            entry.action->getTag() == tag) {
            entry.removed = true;
        }
    });

    if (!_updating && !_compacting) {
        compactEntries();
    }
}

void ActionManager::removeAllActionsFromTarget(Node* target) {
    forEachEntry([target](Entry& entry) {
        if (entry.target == target) {
            entry.removed = true;
        }
    });

    if (!_updating && !_compacting) {
        compactEntries();
    }
}

void ActionManager::removeAllActions() {
    forEachEntry([](Entry& entry) { entry.removed = true; });

    if (!_updating && !_compacting) {
        compactEntries();
    }
}

Action* ActionManager::getActionByTag(int tag, const Node* target) const {
    if (tag == Action::InvalidTag || !target) {
        return nullptr;
    }

    const Entry* match = findFirstEntry([tag, target](const Entry& entry) {
        return !entry.removed && entry.target == target && entry.action &&
               entry.action->getTag() == tag;
    });
    return match ? match->action : nullptr;
}

mstd::size_t ActionManager::getNumberOfRunningActionsInTarget(const Node* target) const {
    if (!target) {
        return 0;
    }

    mstd::size_t count = 0;
    forEachEntry([target, &count](const Entry& entry) {
        if (!entry.removed && entry.target == target && entry.action) {
            ++count;
        }
    });
    return count;
}

mstd::size_t ActionManager::getNumberOfRunningActionsInTargetByTag(const Node* target,
                                                                    int tag) const {
    if (!target || tag == Action::InvalidTag) {
        return 0;
    }

    mstd::size_t count = 0;
    forEachEntry([target, tag, &count](const Entry& entry) {
        if (!entry.removed && entry.target == target && entry.action &&
            entry.action->getTag() == tag) {
            ++count;
        }
    });
    return count;
}

void ActionManager::pauseTarget(Node* target) {
    if (!target) {
        return;
    }

    forEachEntry([target](Entry& entry) {
        if (!entry.removed && entry.target == target) {
            entry.paused = true;
        }
    });
}

void ActionManager::resumeTarget(Node* target) {
    if (!target) {
        return;
    }

    forEachEntry([target](Entry& entry) {
        if (!entry.removed && entry.target == target) {
            entry.paused = false;
        }
    });
}

bool ActionManager::isTargetPaused(const Node* target) const {
    if (!target) {
        return false;
    }

    return findFirstEntry([target](const Entry& entry) {
               return !entry.removed && entry.target == target && entry.paused;
           }) != nullptr;
}

void ActionManager::update(float dt) {
    mergePendingEntries();
    if (_entries.empty()) {
        return;
    }

    _updating = true;
    for (auto& entry : _entries) {
        if (entry.removed || !entry.target || !entry.action) {
            continue;
        }
        if (entry.paused || !entry.target->isRunning() || entry.target->isPaused()) {
            continue;
        }

        entry.action->step(dt);
        if (entry.action->isDone()) {
            entry.action->stop();
            entry.removed = true;
        }
    }
    _updating = false;

    compactEntries();
    mergePendingEntries();
}

mstd::size_t ActionManager::getRunningActionCount() const {
    mstd::size_t count = 0;
    forEachEntry([&count](const Entry& entry) {
        if (!entry.removed && entry.target && entry.action) {
            ++count;
        }
    });
    return count;
}

void ActionManager::addEntry(Entry entry) {
    if (_updating) {
        _pendingEntries.push_back(mstd::move(entry));
        return;
    }
    _entries.push_back(mstd::move(entry));
}

void ActionManager::mergePendingEntries() {
    if (_pendingEntries.empty()) {
        return;
    }

    for (auto& pending : _pendingEntries) {
        if (!pending.removed && pending.target && pending.action) {
            _entries.push_back(mstd::move(pending));
        } else {
            releaseEntry(pending);
        }
    }
    _pendingEntries.clear();
}

void ActionManager::compactVector(mstd::vector<Entry>& entries) {
    for (auto it = entries.begin(); it != entries.end();) {
        if (it->removed || !it->target || !it->action) {
            releaseEntry(*it);
            it = entries.erase(it);
        } else {
            ++it;
        }
    }
}

void ActionManager::compactEntries() {
    if (_compacting) {
        return;
    }

    _compacting = true;
    compactVector(_entries);
    compactVector(_pendingEntries);
    _compacting = false;
}

void ActionManager::releaseEntry(Entry& entry) {
    if (entry.action) {
        Action* action = entry.action;
        entry.action = nullptr;
        action->stop();
        action->release();
    }
    if (entry.target) {
        Node* target = entry.target;
        entry.target = nullptr;
        target->release();
    }
}

} // namespace zocos
