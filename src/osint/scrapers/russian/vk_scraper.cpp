#include "vk_scraper.hpp"
#include <nlohmann/json.hpp>
#include <regex>

namespace songbird {
namespace osint {

bool VkScraper::check_availability() {
    auto response = http_get("https://vk.com/");
    return response.success && response.status_code == 200;
}

PlatformProfile VkScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::VK;

    std::string url = "https://vk.com/" + HttpClient::url_encode(username);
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

    if (response.body.find("\"user_id\":0") != std::string::npos ||
        response.body.find("Страница удалена") != std::string::npos ||
        response.body.find("Страница заблокирована") != std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        profile.error_message = "User not found or deleted";
        return profile;
    }

    return parse_profile_page(response.body, username);
}

PlatformProfile VkScraper::search_name(const std::string& name) {
    PlatformProfile profile;
    profile.platform = Platform::VK;

    std::string url = "https://vk.com/search?c%5Bq%5D=" + HttpClient::url_encode(name) +
                      "&c%5Bsection%5D=people";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    std::regex link_regex("href=\"/([a-zA-Z0-9_.]+)\"[^>]*class=\"[^\"]*search_item");
    std::smatch match;
    if (std::regex_search(response.body, match, link_regex)) {
        return search_username(match[1].str());
    }

    std::regex id_regex("href=\"/id(\\d+)\"");
    if (std::regex_search(response.body, match, id_regex)) {
        return search_username("id" + match[1].str());
    }

    profile.status = ScrapeStatus::NOT_FOUND;
    return profile;
}

PlatformProfile VkScraper::parse_profile_page(const std::string& html,
                                               const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::VK;
    profile.username = username;
    profile.profile_url = "https://vk.com/" + username;
    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("<title>([^<|]+)");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = trim(html_decode(match[1].str()));
    }

    std::regex avatar_regex("\"photo_max\":\"([^\"]+)\"");
    if (!std::regex_search(html, match, avatar_regex)) {
        std::regex avatar2("class=\"page_avatar_img\"[^>]*src=\"([^\"]+)\"");
        std::regex_search(html, match, avatar2);
    }
    if (!match.empty()) {
        profile.avatar_url = html_decode(match[1].str());
    }

    std::regex status_regex("\"status\":\"([^\"]+)\"");
    if (std::regex_search(html, match, status_regex)) {
        profile.bio = html_decode(match[1].str());
    }

    std::regex city_regex("\"city\":\\{[^}]*\"title\":\"([^\"]+)\"");
    if (std::regex_search(html, match, city_regex)) {
        profile.location = html_decode(match[1].str());
    }

    std::regex country_regex("\"country\":\\{[^}]*\"title\":\"([^\"]+)\"");
    if (std::regex_search(html, match, country_regex)) {
        if (!profile.location.empty()) {
            profile.location += ", ";
        }
        profile.location += html_decode(match[1].str());
    }

    std::regex site_regex("\"site\":\"([^\"]+)\"");
    if (std::regex_search(html, match, site_regex)) {
        profile.website = html_decode(match[1].str());
    }

    std::regex followers_regex("\"followers_count\":(\\d+)");
    if (std::regex_search(html, match, followers_regex)) {
        profile.followers = std::stoi(match[1].str());
    }

    std::regex friends_regex("\"friends_count\":(\\d+)");
    if (std::regex_search(html, match, friends_regex)) {
        profile.following = std::stoi(match[1].str());
    }

    std::regex twitter_regex("\"twitter\":\"([^\"]+)\"");
    if (std::regex_search(html, match, twitter_regex)) {
        std::string twitter = match[1].str();
        if (!twitter.empty()) {
            profile.linked_accounts.push_back({
                Platform::TWITTER,
                "https://twitter.com/" + twitter,
                twitter
            });
        }
    }

    std::regex instagram_regex("\"instagram\":\"([^\"]+)\"");
    if (std::regex_search(html, match, instagram_regex)) {
        std::string instagram = match[1].str();
        if (!instagram.empty()) {
            profile.linked_accounts.push_back({
                Platform::INSTAGRAM,
                "https://instagram.com/" + instagram,
                instagram
            });
        }
    }

    std::regex bdate_regex("\"bdate\":\"([^\"]+)\"");
    if (std::regex_search(html, match, bdate_regex)) {
        profile.extra_data["birthday"] = match[1].str();
    }

    std::regex university_regex("\"university_name\":\"([^\"]+)\"");
    if (std::regex_search(html, match, university_regex)) {
        profile.extra_data["university"] = html_decode(match[1].str());
    }

    std::regex verified_regex("\"verified\":(\\d)");
    if (std::regex_search(html, match, verified_regex)) {
        profile.extra_data["verified"] = match[1].str() == "1" ? "true" : "false";
    }

    return profile;
}

PlatformProfile VkScraper::fetch_via_api(const std::string& screen_name) {
    return search_username(screen_name);
}

}
}
