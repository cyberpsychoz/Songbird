#include "twitter_scraper.hpp"
#include <regex>

namespace songbird {
namespace osint {

bool TwitterScraper::check_availability() {
    std::string instance = find_working_instance();
    return !instance.empty();
}

std::string TwitterScraper::find_working_instance() {
    for (const auto& instance : nitter_instances_) {
        std::string url = "https://" + instance + "/";
        auto response = http_get(url);
        if (response.success && response.status_code == 200) {
            nitter_instance_ = instance;
            return instance;
        }
    }
    return "";
}

PlatformProfile TwitterScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::TWITTER;

    if (nitter_instance_.empty()) {
        std::string instance = find_working_instance();
        if (instance.empty()) {
            profile.status = ScrapeStatus::ERROR;
            profile.error_message = "No Nitter instances available";
            return profile;
        }
    }

    std::string url = "https://" + nitter_instance_ + "/" + username;
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 404 ||
        response.body.find("User \"") != std::string::npos &&
        response.body.find("\" not found") != std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    if (response.status_code == 429) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    return parse_nitter_html(response.body, username);
}

std::string TwitterScraper::extract_between(const std::string& html,
                                            const std::string& start,
                                            const std::string& end) {
    size_t start_pos = html.find(start);
    if (start_pos == std::string::npos) return "";
    start_pos += start.length();

    size_t end_pos = html.find(end, start_pos);
    if (end_pos == std::string::npos) return "";

    return html.substr(start_pos, end_pos - start_pos);
}

PlatformProfile TwitterScraper::parse_nitter_html(const std::string& html,
                                                   const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::TWITTER;
    profile.username = username;
    profile.profile_url = "https://twitter.com/" + username;

    if (html.find("class=\"profile-card\"") == std::string::npos &&
        html.find("class=\"profile\"") == std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("<a[^>]*class=\"profile-card-fullname\"[^>]*>([^<]+)</a>");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = trim(html_decode(match[1].str()));
    }

    std::regex avatar_regex("class=\"profile-card-avatar\"[^>]*src=\"([^\"]+)\"");
    if (std::regex_search(html, match, avatar_regex)) {
        profile.avatar_url = match[1].str();
        if (profile.avatar_url.find("http") != 0) {
            profile.avatar_url = "https://" + nitter_instance_ + profile.avatar_url;
        }
    }

    std::regex bio_regex("<div[^>]*class=\"profile-bio\"[^>]*>(.*?)</div>");
    if (std::regex_search(html, match, bio_regex)) {
        profile.bio = trim(strip_html(match[1].str()));
    }

    std::regex location_regex("<span[^>]*class=\"profile-location\"[^>]*>(.*?)</span>");
    if (std::regex_search(html, match, location_regex)) {
        profile.location = trim(strip_html(match[1].str()));
    }

    std::regex website_regex("<a[^>]*class=\"profile-website\"[^>]*href=\"([^\"]+)\"");
    if (std::regex_search(html, match, website_regex)) {
        profile.website = match[1].str();
    }

    std::regex joined_regex("<span[^>]*class=\"profile-joindate\"[^>]*>[^<]*<span[^>]*title=\"([^\"]+)\"");
    if (std::regex_search(html, match, joined_regex)) {
        profile.created_at = match[1].str();
    }

    auto extract_stat = [&](const std::string& stat_class) -> int {
        std::regex stat_regex(stat_class + "[^>]*>.*?<span[^>]*class=\"profile-stat-num\"[^>]*>([^<]+)</span>");
        if (std::regex_search(html, match, stat_regex)) {
            std::string num = match[1].str();
            num.erase(std::remove(num.begin(), num.end(), ','), num.end());
            try {
                if (num.find('K') != std::string::npos) {
                    return static_cast<int>(std::stof(num) * 1000);
                } else if (num.find('M') != std::string::npos) {
                    return static_cast<int>(std::stof(num) * 1000000);
                }
                return std::stoi(num);
            } catch (...) {}
        }
        return 0;
    };

    profile.posts_count = extract_stat("tweets");
    profile.following = extract_stat("following");
    profile.followers = extract_stat("followers");

    return profile;
}

}
}
