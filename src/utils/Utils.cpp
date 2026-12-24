#include <Geode/Geode.hpp>
//#include <km7dev.server_api/ServerAPIEvents.hpp>
#include <asp/iter/Split.hpp>

#include "Utils.hpp"
#include "../managers/SettingsManager.hpp"

using namespace geode::prelude;

std::string const& Utils::RequestUserAgent = "LevelInfo/" + Mod::get()->getVersion().toNonVString();
asp::Duration const Utils::RequestTimeout = asp::Duration::fromSecs(3);

arc::Future<Result<bool, void>> Utils::CheckIfLevelSent(int levelID) {
    if (!Utils::IsOnGdps() && SettingsManager::Other.customSendsEndpoint.empty()) {
        auto req = co_await utils::web::WebRequest()
            .userAgent(Utils::RequestUserAgent)
            .timeout(Utils::RequestTimeout)
            .get(fmt::format("https://sdbc.m336.dev/level/{}", levelID));

        auto body = req.json().unwrapOrDefault();
        auto error = body["error"].asString().unwrapOrDefault();

        if (req.ok() && body.size() > 0 && error.empty() && body["sent"].asBool().isOk()) {
            co_return Ok(body["sent"].asBool().unwrap());
        } else {
            log::warn(
                "Failed requesting to the SendDB cache API: {}. Falling back to the original SendDB API",
                error.size() > 0 ? error : req.errorMessage()
            );
        }
    }

    auto req = co_await utils::web::WebRequest()
        .userAgent(Utils::RequestUserAgent)
        .timeout(Utils::RequestTimeout)
        .get((SettingsManager::Other.customSendsEndpoint.empty()
            ? "https://api.senddb.dev/api/v1/level/"
            : SettingsManager::Other.customSendsEndpoint)
            + utils::numToString(levelID));

    auto body = req.json().unwrapOrDefault();

    if (!req.ok() || body.size() <= 0) {
        auto error = req.errorMessage();

        log::error(
            "Failed requesting to the SendDB API: {}",
            error.size() > 0 ? error : req.string().unwrap()
        );
        co_return Err();
    }

    co_return Ok(body["sends"].size() > 0 ? true : false);
};

// https://github.com/hiimjasmine00/jasmine-tools/blob/6b6a3b00536a341791eb0de33e53b63c49baa8df/src/jasmine.cpp#L39-L66
bool Utils::IsOnGdps() {
    static const bool isOnGdps = []() -> bool {
        std::string url;

//         if (Loader::get()->isModLoaded("km7dev.server_api")) {
//             url = ServerAPIEvents::getCurrentServer().url;
//             if (!url.empty() && url!= "NONE_REGISTERED") {
//                 while (url.ends_with("/")) url.pop_back();
//             } else {
//                 url = "";
//             }
//         }

        // https://github.com/Cvolton/betterinfo-geode/blob/f498ce883bbe50c55521f99ee7dd103e827b2d31/src/utils/ServerUtils.cpp#L34-L54
        if (url.empty()) {
            static_assert(GEODE_COMP_GD_VERSION == 22091, "Incompatible GD version for GDPS check");
            url = std::string(
                reinterpret_cast<const char *>(base::get() +
                    GEODE_WINDOWS(0x758A88)
                    GEODE_ARM_MAC(0x946e1e)
                    GEODE_INTEL_MAC(0xa5c98d)
                    GEODE_ANDROID64(0x11483C0)
                    GEODE_ANDROID32(0xB9D75A)
                    GEODE_IOS(0x7f1da1)
                ), 34
            );
        }

        return url.find("://www.boomlings.com/database") == std::string::npos;
    }();

    return isOnGdps;
}

std::string Utils::GetGameVersion(int gameVersion) {
    // https://wyliemaster.github.io/gddocs/#/resources/server/level
    // "Versions 1.0 to 1.6 use version numbers 1 to 7 respectively."
    if (gameVersion >= 1 && gameVersion <= 7)
        return fmt::format("1.{}", gameVersion - 1);

    // "Version 10 is 1.7."
    if (gameVersion == 10)
        return "1.7";

    // "Otherwise, divide the version number by ten to get the correct number."
    if (gameVersion > 10)
        return fmt::format("{}.{}", gameVersion / 10, gameVersion % 10);

    return "N/A";
}

// Apparently std::format needs the formats installed so let's just do this manually
std::string Utils::FormatNumber(size_t number) {
    if (number == 0)
        return "N/A";

    auto string = utils::numToString(number);

    if (SettingsManager::Display.separator != "None")
        for (int i = string.size() - 3; i > 0; i -= 3)
            string.insert(i, SettingsManager::Display.separator == "Comma" ? "," : " ");

    return string;
};

std::string Utils::FormatTime(std::chrono::seconds seconds) {
    if (seconds.count() == 0)
        return "N/A";
    
    std::string string;
    auto hours = std::chrono::duration_cast<std::chrono::hours>(seconds).count();
    if (hours > 0)
        string += utils::numToString(hours) + "h";

    auto minutes = std::chrono::duration_cast<std::chrono::minutes>(seconds).count() % 60;
    if (minutes > 0)
        string += utils::numToString(minutes) + "m";

    string += utils::numToString(seconds.count() % 60) + "s";
    
    return string;
};

std::string Utils::FormatIndicator(std::string_view name, std::string_view emoji, std::string_view value) {
    if (SettingsManager::Display.indicator == "Text & emoji") {
        return fmt::format("{} {}: {}", emoji, name, value);
    } else if (SettingsManager::Display.indicator == "Emoji only") {
        return fmt::format("{} {}", emoji, value);
    } else {
        return fmt::format("{}: {}", name, value);
    }
}

bool Utils::ObjectHasKeyValue(std::string_view object, std::string_view key, std::string_view value) {
    std::string needle = std::string(key) + "," + std::string(value);

    return object == needle
        || object.starts_with(needle + ",")
        || object.find("," + needle + ",") != std::string::npos
        || object.ends_with("," + needle);
};

// This could have been made more simply but I wanted to be extra sure it doesn't accidentally
// catch something in a Base64 string
bool Utils::ObjectIsLevelSettings(std::string_view object) {
    if (object.starts_with("k"))
        return true;

    bool isKey = true;
    for (auto token : asp::iter::split(object, ',')) {
        if (isKey) {
            for (char character : token) {
                if (character < '0' || character > '9')
                    return true;
            }
        }

        isKey = !isKey;
    }

    return false;
};