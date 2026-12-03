#pragma once

#include "base/ZCRef.h"

#include "base/ZCStd.h"

namespace zocos {

class PoolManager;

class AutoreleasePool {
public:
    explicit AutoreleasePool(mstd::string name = "autorelease pool");
    ~AutoreleasePool();

    AutoreleasePool(const AutoreleasePool&) = delete;
    AutoreleasePool& operator=(const AutoreleasePool&) = delete;
    AutoreleasePool(AutoreleasePool&&) = delete;
    AutoreleasePool& operator=(AutoreleasePool&&) = delete;

    void addObject(Ref* object);
    void clear();

    const mstd::string& getName() const { return _name; }
    mstd::size_t size() const { return _managedObjects.size(); }

private:
    friend class PoolManager;

    AutoreleasePool(mstd::string name, bool managedByPoolManager);

    mstd::string _name;
    bool _managedByPoolManager{true};
    mstd::vector<Ref*> _managedObjects;
};

class PoolManager {
public:
    static PoolManager& getInstance();

    PoolManager(const PoolManager&) = delete;
    PoolManager& operator=(const PoolManager&) = delete;
    PoolManager(PoolManager&&) = delete;
    PoolManager& operator=(PoolManager&&) = delete;

    AutoreleasePool* getCurrentPool() const;
    void clearRootPool();

    void push(AutoreleasePool* pool);
    void pop(AutoreleasePool* pool);

private:
    PoolManager();
    ~PoolManager();

    AutoreleasePool _rootPool;
    mstd::vector<AutoreleasePool*> _poolStack;
};

} // namespace zocos
