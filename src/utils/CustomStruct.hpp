#pragma once

namespace CustomStruct {
    struct DisplaySettings {
        int widthOffset;
        int heightOffset;
        float size;
        float opacity;
        cocos2d::ccColor3B color;
        std::string separator;
        std::string indicator;

        cocos2d::CCPoint getPosition() const {
            auto winSize = cocos2d::CCDirector::get()->getWinSize();

            return {
                winSize.width * 0.2f + widthOffset,
                winSize.height * 0.7f + heightOffset
            };
        }
    };

    struct ToggleSettings {
        bool requestedStars;
        bool featuredRank;
        bool objectCount;
        bool ldmObjectCount;
        bool gameVersion;
        bool levelVersion;
        bool ldmExistence;
        bool sent;
        bool levelID;
        bool originalLevel;
        bool twoPlayerMode;
        bool editorTime;
        bool editorTimeCopies;
        bool attempts;
        bool jumps;
        bool clicks;
        bool attemptTime;

        bool anyEnabled() const {
            return requestedStars || featuredRank || objectCount || ldmObjectCount || gameVersion ||
                levelVersion || ldmExistence || sent || levelID || originalLevel || twoPlayerMode ||
                editorTime || editorTimeCopies || attempts || jumps || clicks || attemptTime;
        }
    };

    struct OtherSettings {
        bool enableSentCache;
        bool enableObjectCache;
        int maxSentCacheLimit;
        int maxSentCacheExpiration;
        int maxObjectCacheLimit;
        std::string customSendsEndpoint;
        bool showGDPSWarning;
    };

    struct SentCacheEntry {
        bool sent;
        time_t timestamp;
    };

    struct ObjectCounts {
        std::optional<size_t> total;
        std::optional<size_t> ldm;
    };
    struct ObjectCacheEntry {
        int version;
        ObjectCounts objects;
    };
}

template <>
struct matjson::Serialize<CustomStruct::SentCacheEntry> {
    static geode::Result<CustomStruct::SentCacheEntry> fromJson(matjson::Value const& value) {
        GEODE_UNWRAP_INTO(bool sent, value["sent"].asBool());
        GEODE_UNWRAP_INTO(time_t timestamp, value["timestamp"].asInt());

        return geode::Ok(CustomStruct::SentCacheEntry { sent, timestamp });
    }
    static matjson::Value toJson(CustomStruct::SentCacheEntry const& entry) {
        return matjson::makeObject({
            { "sent", entry.sent },
            { "timestamp", entry.timestamp }
        });
    }
};

template <>
struct matjson::Serialize<CustomStruct::ObjectCacheEntry> {
    static geode::Result<CustomStruct::ObjectCacheEntry> fromJson(matjson::Value const& value) {
        GEODE_UNWRAP_INTO(int version, value["version"].asInt());
        auto objects = value["objects"];

        std::optional<size_t> total;
        if (!objects["total"].isNull()) {
            GEODE_UNWRAP_INTO(size_t amount, objects["total"].asInt());
            total = amount;
        }

        std::optional<size_t> ldm;
        if (!objects["ldm"].isNull()) {
            GEODE_UNWRAP_INTO(size_t amount, objects["ldm"].asInt());
            ldm = amount;
        }

        return geode::Ok(CustomStruct::ObjectCacheEntry {
            version,
            CustomStruct::ObjectCounts { total, ldm }
        });
    }

    static matjson::Value toJson(CustomStruct::ObjectCacheEntry const& entry) {
        return matjson::makeObject({
            { "version", entry.version },
            { "objects", matjson::makeObject({
                { "total", entry.objects.total ? matjson::Value(*entry.objects.total) : matjson::Value(nullptr) },
                { "ldm", entry.objects.ldm ? matjson::Value(*entry.objects.ldm) : matjson::Value(nullptr) }
            })}
        });
    }
};