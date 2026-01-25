#include "stackoverflow_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool StackoverflowScraper::check_availability() {
    auto response = http_get("https://api.stackexchange.com/2.3/info?site=stackoverflow");
    return response.success && response.status_code == 200;
}

PlatformProfile StackoverflowScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::STACKOVERFLOW;

    std::string url = "https://api.stackexchange.com/2.3/users?order=desc&sort=reputation"
                      "&inname=" + HttpClient::url_encode(username) +
                      "&site=stackoverflow&filter=!BTeL*Mb3T(bVTzgG0d";

    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 429) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        if (!json.contains("items") || !json["items"].is_array() || json["items"].empty()) {
            profile.status = ScrapeStatus::NOT_FOUND;
            return profile;
        }

        for (const auto& user : json["items"]) {
            std::string display_name = user.value("display_name", "");
            if (display_name == username || display_name.find(username) != std::string::npos) {
                return parse_user(user);
            }
        }

        return parse_user(json["items"][0]);

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

PlatformProfile StackoverflowScraper::search_name(const std::string& name) {
    return search_username(name);
}

PlatformProfile StackoverflowScraper::parse_user(const nlohmann::json& user) {
    PlatformProfile profile;
    profile.platform = Platform::STACKOVERFLOW;
    profile.status = ScrapeStatus::SUCCESS;

    profile.username = user.value("display_name", "");
    profile.display_name = profile.username;
    profile.avatar_url = user.value("profile_image", "");
    profile.profile_url = user.value("link", "");
    profile.location = user.value("location", "");
    profile.website = user.value("website_url", "");

    if (user.contains("about_me") && !user["about_me"].is_null()) {
        profile.bio = strip_html(user["about_me"].get<std::string>());
    }

    profile.extra_data["reputation"] = std::to_string(user.value("reputation", 0));
    profile.extra_data["gold_badges"] = std::to_string(
        user.contains("badge_counts") ? user["badge_counts"].value("gold", 0) : 0);
    profile.extra_data["silver_badges"] = std::to_string(
        user.contains("badge_counts") ? user["badge_counts"].value("silver", 0) : 0);
    profile.extra_data["bronze_badges"] = std::to_string(
        user.contains("badge_counts") ? user["badge_counts"].value("bronze", 0) : 0);

    if (user.contains("creation_date")) {
        profile.created_at = std::to_string(user["creation_date"].get<int64_t>());
    }
    if (user.contains("last_access_date")) {
        profile.last_active = std::to_string(user["last_access_date"].get<int64_t>());
    }

    profile.posts_count = user.value("answer_count", 0) + user.value("question_count", 0);

    return profile;
}

}
}
