#include "ObjectCacheManager.hpp"
#include "SettingsManager.hpp"

using namespace geode::prelude;

std::shared_mutex ObjectCacheManager::Mutex;
std::unordered_map<int, CustomStruct::ObjectCacheEntry> ObjectCacheManager::Cache = {};

asp::fs::Path ObjectCacheManager::CachePath = Mod::get()->getSaveDir() / "object_cache.json";

void ObjectCacheManager::SaveCache() {
    std::shared_lock lock(Mutex);

    matjson::Value cache = {};

    for (auto& entry : ObjectCacheManager::Cache)
        cache[utils::numToString(entry.first)] = entry.second;

    if (cache.size() == 0)
        return;

    auto result = utils::file::writeToJson(CachePath, cache);
    if (!result.isOk()) {
        log::error("Could not save levels' object counts cache: {}", result.unwrapErr());
        return;
    }
};

void ObjectCacheManager::LoadCache() {
    std::unique_lock lock(Mutex);

    if (!ObjectCacheManager::CachePath.exists())
        return;

    auto result = utils::file::readFromJson<matjson::Value>(ObjectCacheManager::CachePath);
    if (!result.isOk()) {
        log::error("Could not load levels' object counts cache: {}", result.unwrapErr());
        return;
    }

    for (auto& [key, value] : result.unwrap())
        ObjectCacheManager::Cache[utils::numFromString<int>(key).unwrap()] = value.as<CustomStruct::ObjectCacheEntry>().unwrap();

    log::info("Loaded {} locally saved level(s) in the level's object counts cache", ObjectCacheManager::Cache.size());
};

void ObjectCacheManager::DeleteCache() {
    if (ObjectCacheManager::CachePath.exists()) {
        auto result = asp::fs::remove(ObjectCacheManager::CachePath);
    
        if (result.isErr())
            log::error("Failed deleting existing cache at {}: {}", ObjectCacheManager::CachePath, result.unwrapErr());
    }
};

void ObjectCacheManager::ClearCache(int newLimit) {
    std::unique_lock lock(Mutex);

    if (newLimit > 0 && ObjectCacheManager::Cache.size() > newLimit) {
        ObjectCacheManager::Cache.erase(
            ObjectCacheManager::Cache.begin(),
            std::next(ObjectCacheManager::Cache.begin(), ObjectCacheManager::Cache.size() - newLimit)
        );
    } else {
        ObjectCacheManager::Cache.clear();
    }

    // Save all levels in the object cache
    async::runtime().spawnBlocking<void>([] {
        ObjectCacheManager::SaveCache();
    });
};

void ObjectCacheManager::SaveLevel(int levelID, int version, CustomStruct::ObjectCounts objects) {
    {
        std::unique_lock lock(Mutex);

        if (ObjectCacheManager::Cache.size() >= SettingsManager::Other.maxObjectCacheLimit)
            ObjectCacheManager::Cache.erase(ObjectCacheManager::Cache.begin());

        ObjectCacheManager::Cache[levelID] = { version, objects };
    }
    
    // Save all levels in the object cache
    async::runtime().spawnBlocking<void>([] {
        ObjectCacheManager::SaveCache();
    });
};

std::optional<std::pair<int, CustomStruct::ObjectCounts>> ObjectCacheManager::GetLevel(int levelID) {
    std::unique_lock lock(Mutex);
    
    if (ObjectCacheManager::Cache.contains(levelID)) {
        auto& entry = ObjectCacheManager::Cache[levelID];
        return std::pair(entry.version, entry.objects);
    }

    // Returns nothing if the level isn't in the cache
    return std::nullopt;
};

void ObjectCacheManager::DeleteLevel(int levelID) {
    std::unique_lock lock(Mutex);

    if (!ObjectCacheManager::Cache.contains(levelID))
        return;

    ObjectCacheManager::Cache.erase(levelID);

    // Save all levels in the object cache
    async::runtime().spawnBlocking<void>([] {
        ObjectCacheManager::SaveCache();
    });
};

// Load the cache on startup
$execute {
    async::runtime().spawnBlocking<void>([] {
        ObjectCacheManager::LoadCache();
    });
};