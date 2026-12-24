#include <Geode/Geode.hpp>

#include "SentCacheManager.hpp"
#include "SettingsManager.hpp"

using namespace geode::prelude;

std::shared_mutex SentCacheManager::Mutex;
std::unordered_map<int, CustomStruct::SentCacheEntry> SentCacheManager::Cache = {};
std::deque<int> SentCacheManager::Order;
std::mutex SentCacheManager::SaveMutex;

asp::fs::Path SentCacheManager::CachePath = Mod::get()->getSaveDir() / "sent_cache.json";

void SentCacheManager::SaveCache() {
    std::lock_guard saveLock(SaveMutex);

    matjson::Value cache = {};
    {
        std::shared_lock lock(Mutex);
        for (int levelID : SentCacheManager::Order)
            cache[utils::numToString(levelID)] = SentCacheManager::Cache.at(levelID);
    }

    if (cache.size() == 0) {
        if (SentCacheManager::CachePath.exists()) {
            auto result = asp::fs::remove(SentCacheManager::CachePath);
            if (result.isErr())
                log::error("Failed deleting empty sent cache file at {}: {}", SentCacheManager::CachePath, result.unwrapErr());
        }
        return;
    }

    auto result = utils::file::writeStringSafe(CachePath, matjson::Value(cache).dump());
    if (!result.isOk()) {
        log::error("Could not save sent levels cache: {}", result.unwrapErr());
        return;
    }
};

void SentCacheManager::LoadCache() {
    std::unique_lock lock(Mutex);

    if (!SentCacheManager::CachePath.exists())
        return;

    auto result = utils::file::readFromJson<matjson::Value>(SentCacheManager::CachePath);
    if (!result.isOk()) {
        log::error("Could not load sent levels cache: {}", result.unwrapErr());
        return;
    }

    for (auto& [key, value] : result.unwrap()) {
        auto levelID = utils::numFromString<int>(key);
        if (!levelID.isOk()) {
            log::warn("Skipping malformed sent cache entry key: {}", key);
            continue;
        }

        auto entry = value.as<CustomStruct::SentCacheEntry>();
        if (!entry.isOk()) {
            log::warn("Skipping malformed sent cache entry for level {}: {}", key, entry.unwrapErr());
            continue;
        }

        int id = levelID.unwrap();
        if (!SentCacheManager::Cache.contains(id))
            SentCacheManager::Order.push_back(id);
        SentCacheManager::Cache[id] = entry.unwrap();
    }

    log::info("Loaded {} locally saved level(s) in the sent levels cache", SentCacheManager::Cache.size());
};

void SentCacheManager::DeleteCache() {
    std::unique_lock lock(Mutex);

    SentCacheManager::Cache.clear();
    SentCacheManager::Order.clear();

    if (SentCacheManager::CachePath.exists()) {
        auto result = asp::fs::remove(SentCacheManager::CachePath);
    
        if (result.isErr())
            log::error("Failed deleting existing cache at {}: {}", SentCacheManager::CachePath, result.unwrapErr());
    }
};

void SentCacheManager::ClearCache(int newLimit) {
    std::unique_lock lock(Mutex);

    if (newLimit <= 0) {
        SentCacheManager::Cache.clear();
        SentCacheManager::Order.clear();
    } else {
        while (SentCacheManager::Cache.size() > static_cast<size_t>(newLimit)) {
            SentCacheManager::Cache.erase(SentCacheManager::Order.front());
            SentCacheManager::Order.pop_front();
        }
    }

    // Save all levels in the sent cache
    async::runtime().spawnBlocking<void>([] {
        SentCacheManager::SaveCache();
    });
};

void SentCacheManager::SaveLevel(int levelID, bool sent) {
    {
        std::unique_lock lock(Mutex);

        if (!SentCacheManager::Cache.contains(levelID)) {
            if (SentCacheManager::Cache.size() >= static_cast<size_t>(SettingsManager::Other.maxSentCacheLimit)) {
                SentCacheManager::Cache.erase(SentCacheManager::Order.front());
                SentCacheManager::Order.pop_front();
            }
            SentCacheManager::Order.push_back(levelID);
        }

        SentCacheManager::Cache[levelID] = {
            sent,
            sent ? 0 : std::time(nullptr) // Timestamp will always be 0 for sent levels as to not waste memory (there's no need to check their expiration later on)
        };
    }
    
    // Save all levels in the sent cache
    async::runtime().spawnBlocking<void>([] {
        SentCacheManager::SaveCache();
    });
};

std::optional<bool> SentCacheManager::GetLevel(int levelID) {
    std::unique_lock lock(Mutex);
    
    if (SentCacheManager::Cache.contains(levelID)) {
        auto& entry = SentCacheManager::Cache[levelID];

        if (entry.sent)
            return true;

        // If the level isn't sent, check if it's past the expiration to check if it
        // was sent again
        if (entry.timestamp + SettingsManager::Other.maxSentCacheExpiration > std::time(nullptr))
            return false;

        // If it's past the expiration delete it from the cache as said before
        SentCacheManager::Cache.erase(levelID);
        std::erase(SentCacheManager::Order, levelID);

        // Save all levels in the sent cache
        async::runtime().spawnBlocking<void>([] {
            SentCacheManager::SaveCache();
        });
    }

    // Returns nothing if the level isn't in the cache or the level was not sent and
    // was past the expiration
    return std::nullopt;
};

void SentCacheManager::DeleteLevel(int levelID) {
    std::unique_lock lock(Mutex);

    if (!SentCacheManager::Cache.contains(levelID))
        return;
    
    SentCacheManager::Cache.erase(levelID);
    std::erase(SentCacheManager::Order, levelID);

    // Save all levels in the sent cache
    async::runtime().spawnBlocking<void>([] {
        SentCacheManager::SaveCache();
    });
};

// Load the cache on startup
$execute {
    async::runtime().spawnBlocking<void>([] {
        SentCacheManager::LoadCache();
    });
};