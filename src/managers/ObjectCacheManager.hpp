#pragma once
#include <shared_mutex>
#include <deque>
#include <mutex>
#include <asp/fs/fs.hpp>

#include "../utils/CustomStruct.hpp"

class ObjectCacheManager {
private:
    static std::shared_mutex Mutex;
    static std::unordered_map<int, CustomStruct::ObjectCacheEntry> Cache;
    static std::deque<int> Order;
    static std::mutex SaveMutex;

    static asp::fs::Path CachePath;

public:
    static void SaveCache();
    static void LoadCache();
    static void DeleteCache();
    static void ClearCache(int newLimit = 0);

    static void SaveLevel(int levelID, int version, CustomStruct::ObjectCounts objects);
    static std::optional<std::pair<int, CustomStruct::ObjectCounts>> GetLevel(int levelID);
    static void DeleteLevel(int levelID);
};