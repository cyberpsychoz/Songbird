#include "linkedin_scraper.hpp"
#include <regex>

namespace songbird {
namespace osint {

bool LinkedinScraper::check_availability() {
    auto response = http_get("https://www.linkedin.com/");
    return response.success;
}

PlatformProfile LinkedinScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::LINKEDIN;

    std::string url = "https://www.linkedin.com/in/" + HttpClient::url_encode(username) + "/";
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

    if (response.status_code == 999 || response.status_code == 403) {
        profile.status = ScrapeStatus::BLOCKED;
        profile.error_message = "LinkedIn blocked access";
        return profile;
    }

    if (response.body.find("authwall") != std::string::npos ||
        response.body.find("Sign in") != std::string::npos) {
        profile.status = ScrapeStatus::BLOCKED;
        profile.error_message = "Login required";
        return profile;
    }

    return parse_public_profile(response.body, username);
}

PlatformProfile LinkedinScraper::search_name(const std::string& name) {
    PlatformProfile profile;
    profile.platform = Platform::LINKEDIN;
    profile.status = ScrapeStatus::ERROR;
    profile.error_message = "Name search requires login";
    return profile;
}

PlatformProfile LinkedinScraper::parse_public_profile(const std::string& html,
                                                       const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::LINKEDIN;
    profile.username = username;
    profile.profile_url = "https://www.linkedin.com/in/" + username + "/";

    if (html.find("profile-section") == std::string::npos &&
        html.find("\"@type\":\"Person\"") == std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("<title>([^|<-]+)");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = trim(match[1].str());
    }

    std::regex headline_regex("\"headline\":\"([^\"]+)\"");
    if (std::regex_search(html, match, headline_regex)) {
        profile.bio = html_decode(match[1].str());
    }

    std::regex location_regex("\"addressLocality\":\"([^\"]+)\"");
    if (std::regex_search(html, match, location_regex)) {
        profile.location = html_decode(match[1].str());
    }
    if (profile.location.empty()) {
        std::regex loc2("\"location\":\"([^\"]+)\"");
        if (std::regex_search(html, match, loc2)) {
            profile.location = html_decode(match[1].str());
        }
    }

    std::regex avatar_regex("\"image\":\"([^\"]+)\"");
    if (std::regex_search(html, match, avatar_regex)) {
        profile.avatar_url = html_decode(match[1].str());
    }

    std::regex company_regex("\"worksFor\":\\{[^}]*\"name\":\"([^\"]+)\"");
    if (std::regex_search(html, match, company_regex)) {
        profile.extra_data["company"] = html_decode(match[1].str());
    }

    std::regex connections_regex("(\\d+)[+]? connections");
    if (std::regex_search(html, match, connections_regex)) {
        profile.followers = std::stoi(match[1].str());
    }

    return profile;
}

}
}
