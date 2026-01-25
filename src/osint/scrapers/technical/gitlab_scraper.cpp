#include "gitlab_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool GitlabScraper::check_availability() {
    auto response = http_get("https://gitlab.com/api/v4/version");
    return response.success;
}

PlatformProfile GitlabScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::GITLAB;

    std::string url = "https://gitlab.com/api/v4/users?username=" +
                      HttpClient::url_encode(username);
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
        if (!json.is_array() || json.empty()) {
            profile.status = ScrapeStatus::NOT_FOUND;
            return profile;
        }

        auto user = json[0];
        profile.status = ScrapeStatus::SUCCESS;
        profile.username = user.value("username", "");
        profile.display_name = user.value("name", "");
        profile.bio = user.value("bio", "");
        profile.avatar_url = user.value("avatar_url", "");
        profile.profile_url = user.value("web_url", "");
        profile.location = user.value("location", "");
        profile.website = user.value("website_url", "");

        if (user.contains("twitter") && !user["twitter"].is_null()) {
            std::string twitter = user["twitter"].get<std::string>();
            if (!twitter.empty()) {
                profile.linked_accounts.push_back({
                    Platform::TWITTER,
                    "https://twitter.com/" + twitter,
                    twitter
                });
            }
        }
        if (user.contains("linkedin") && !user["linkedin"].is_null()) {
            std::string linkedin = user["linkedin"].get<std::string>();
            if (!linkedin.empty()) {
                profile.linked_accounts.push_back({
                    Platform::LINKEDIN,
                    "https://linkedin.com/in/" + linkedin,
                    linkedin
                });
            }
        }
        if (user.contains("organization") && !user["organization"].is_null()) {
            profile.extra_data["organization"] = user["organization"].get<std::string>();
        }
        if (user.contains("job_title") && !user["job_title"].is_null()) {
            profile.extra_data["job_title"] = user["job_title"].get<std::string>();
        }

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

PlatformProfile GitlabScraper::search_name(const std::string& name) {
    PlatformProfile profile;
    profile.platform = Platform::GITLAB;

    std::string url = "https://gitlab.com/api/v4/users?search=" +
                      HttpClient::url_encode(name);
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        if (json.is_array() && !json.empty()) {
            std::string username = json[0]["username"].get<std::string>();
            return search_username(username);
        }
    } catch (...) {}

    profile.status = ScrapeStatus::NOT_FOUND;
    return profile;
}

PlatformProfile GitlabScraper::parse_user_response(const std::string& json) {
    return search_username("");
}

}
}
