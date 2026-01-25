#include "hackernews_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool HackernewsScraper::check_availability() {
    auto response = http_get("https://hacker-news.firebaseio.com/v0/topstories.json?print=pretty");
    return response.success && response.status_code == 200;
}

PlatformProfile HackernewsScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::HACKERNEWS;

    std::string url = "https://hacker-news.firebaseio.com/v0/user/" +
                      HttpClient::url_encode(username) + ".json";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.body == "null" || response.body.empty()) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);

        profile.status = ScrapeStatus::SUCCESS;
        profile.username = json.value("id", "");
        profile.display_name = profile.username;
        profile.profile_url = "https://news.ycombinator.com/user?id=" + profile.username;

        if (json.contains("about") && !json["about"].is_null()) {
            profile.bio = strip_html(json["about"].get<std::string>());
        }

        profile.extra_data["karma"] = std::to_string(json.value("karma", 0));

        if (json.contains("created")) {
            profile.created_at = std::to_string(json["created"].get<int64_t>());
        }

        if (json.contains("submitted") && json["submitted"].is_array()) {
            profile.posts_count = static_cast<int>(json["submitted"].size());
        }

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

}
}
