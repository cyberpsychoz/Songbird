#include "instagram_scraper.hpp"
#include <nlohmann/json.hpp>
#include <regex>

namespace songbird {
namespace osint {

bool InstagramScraper::check_availability() {
    auto response = http_get("https://www.instagram.com/");
    return response.success && response.status_code == 200;
}

PlatformProfile InstagramScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::INSTAGRAM;

    std::string url = "https://www.instagram.com/" + HttpClient::url_encode(username) + "/";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 404) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    if (response.status_code == 429) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    if (response.body.find("Login") != std::string::npos &&
        response.body.find("Sign up") != std::string::npos &&
        response.body.find("\"user\":") == std::string::npos) {
        profile.status = ScrapeStatus::BLOCKED;
        profile.error_message = "Login required";
        return profile;
    }

    return parse_profile_page(response.body, username);
}

std::string InstagramScraper::extract_json_from_script(const std::string& html) {
    std::regex script_regex("window\\._sharedData\\s*=\\s*(\\{.*?\\});");
    std::smatch match;
    if (std::regex_search(html, match, script_regex)) {
        return match[1].str();
    }

    std::regex json_regex("\"user\":\\s*(\\{[^}]+\"username\":\"[^\"]+\"[^}]+\\})");
    if (std::regex_search(html, match, json_regex)) {
        return match[1].str();
    }

    return "";
}

PlatformProfile InstagramScraper::parse_profile_page(const std::string& html,
                                                      const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::INSTAGRAM;
    profile.username = username;
    profile.profile_url = "https://www.instagram.com/" + username + "/";

    std::string json_str = extract_json_from_script(html);
    if (!json_str.empty()) {
        try {
            auto json = nlohmann::json::parse(json_str);

            nlohmann::json user;
            if (json.contains("entry_data") && json["entry_data"].contains("ProfilePage")) {
                user = json["entry_data"]["ProfilePage"][0]["graphql"]["user"];
            } else if (json.contains("username")) {
                user = json;
            }

            if (!user.empty()) {
                profile.status = ScrapeStatus::SUCCESS;
                profile.display_name = user.value("full_name", "");
                profile.bio = user.value("biography", "");
                profile.avatar_url = user.value("profile_pic_url_hd",
                                     user.value("profile_pic_url", ""));
                profile.website = user.value("external_url", "");
                profile.followers = user.value("edge_followed_by",
                                    nlohmann::json::object()).value("count", 0);
                profile.following = user.value("edge_follow",
                                    nlohmann::json::object()).value("count", 0);
                profile.posts_count = user.value("edge_owner_to_timeline_media",
                                      nlohmann::json::object()).value("count", 0);
                profile.extra_data["is_private"] = user.value("is_private", false) ? "true" : "false";
                profile.extra_data["is_verified"] = user.value("is_verified", false) ? "true" : "false";
                return profile;
            }
        } catch (...) {}
    }

    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("<title>([^<(]+)");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = trim(match[1].str());
    }

    std::regex bio_regex("\"biography\":\"([^\"]+)\"");
    if (std::regex_search(html, match, bio_regex)) {
        profile.bio = html_decode(match[1].str());
    }

    std::regex avatar_regex("\"profile_pic_url_hd\":\"([^\"]+)\"");
    if (!std::regex_search(html, match, avatar_regex)) {
        std::regex avatar_regex2("\"profile_pic_url\":\"([^\"]+)\"");
        std::regex_search(html, match, avatar_regex2);
    }
    if (!match.empty()) {
        profile.avatar_url = html_decode(match[1].str());
    }

    std::regex followers_regex("\"edge_followed_by\":\\{\"count\":(\\d+)");
    if (std::regex_search(html, match, followers_regex)) {
        profile.followers = std::stoi(match[1].str());
    }

    std::regex following_regex("\"edge_follow\":\\{\"count\":(\\d+)");
    if (std::regex_search(html, match, following_regex)) {
        profile.following = std::stoi(match[1].str());
    }

    std::regex posts_regex("\"edge_owner_to_timeline_media\":\\{\"count\":(\\d+)");
    if (std::regex_search(html, match, posts_regex)) {
        profile.posts_count = std::stoi(match[1].str());
    }

    return profile;
}

}
}
