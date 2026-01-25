#include "ok_scraper.hpp"
#include <regex>

namespace songbird {
namespace osint {

bool OkScraper::check_availability() {
    auto response = http_get("https://ok.ru/");
    return response.success && response.status_code == 200;
}

PlatformProfile OkScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::OK;

    std::string url;
    if (username.find_first_not_of("0123456789") == std::string::npos) {
        url = "https://ok.ru/profile/" + username;
    } else {
        url = "https://ok.ru/" + HttpClient::url_encode(username);
    }

    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 404 ||
        response.body.find("Страница не найдена") != std::string::npos ||
        response.body.find("Профиль удалён") != std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    if (response.body.find("st.redirect") != std::string::npos &&
        response.body.find("st.cmd=anonymMain") != std::string::npos) {
        profile.status = ScrapeStatus::BLOCKED;
        profile.error_message = "Login required";
        return profile;
    }

    return parse_profile_page(response.body, username);
}

PlatformProfile OkScraper::search_name(const std::string& name) {
    PlatformProfile profile;
    profile.platform = Platform::OK;

    std::string url = "https://ok.ru/search?st.query=" + HttpClient::url_encode(name) +
                      "&st.cmd=searchResult&st.mode=Users";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    std::regex link_regex("href=\"/profile/(\\d+)\"");
    std::smatch match;
    if (std::regex_search(response.body, match, link_regex)) {
        return search_username(match[1].str());
    }

    profile.status = ScrapeStatus::NOT_FOUND;
    return profile;
}

PlatformProfile OkScraper::parse_profile_page(const std::string& html,
                                               const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::OK;
    profile.username = username;
    profile.profile_url = "https://ok.ru/profile/" + username;
    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("\"userName\":\"([^\"]+)\"");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = html_decode(match[1].str());
    }
    if (profile.display_name.empty()) {
        std::regex title_regex("<title>([^<|]+)");
        if (std::regex_search(html, match, title_regex)) {
            profile.display_name = trim(html_decode(match[1].str()));
        }
    }

    std::regex avatar_regex("\"userPic\":\"([^\"]+)\"");
    if (std::regex_search(html, match, avatar_regex)) {
        profile.avatar_url = html_decode(match[1].str());
    }
    if (profile.avatar_url.empty()) {
        std::regex avatar2("class=\"entity-avatar[^\"]*\"[^>]*src=\"([^\"]+)\"");
        if (std::regex_search(html, match, avatar2)) {
            profile.avatar_url = match[1].str();
        }
    }

    std::regex status_regex("\"userStatus\":\"([^\"]+)\"");
    if (std::regex_search(html, match, status_regex)) {
        profile.bio = html_decode(match[1].str());
    }

    std::regex city_regex("\"city\":\"([^\"]+)\"");
    if (std::regex_search(html, match, city_regex)) {
        profile.location = html_decode(match[1].str());
    }

    std::regex country_regex("\"country\":\"([^\"]+)\"");
    if (std::regex_search(html, match, country_regex)) {
        if (!profile.location.empty()) {
            profile.location += ", ";
        }
        profile.location += html_decode(match[1].str());
    }

    std::regex friends_regex("\"friendsCount\":(\\d+)");
    if (std::regex_search(html, match, friends_regex)) {
        profile.following = std::stoi(match[1].str());
    }

    std::regex followers_regex("\"followersCount\":(\\d+)");
    if (std::regex_search(html, match, followers_regex)) {
        profile.followers = std::stoi(match[1].str());
    }

    std::regex age_regex("\"age\":(\\d+)");
    if (std::regex_search(html, match, age_regex)) {
        profile.extra_data["age"] = match[1].str();
    }

    std::regex birthday_regex("\"birthday\":\"([^\"]+)\"");
    if (std::regex_search(html, match, birthday_regex)) {
        profile.extra_data["birthday"] = match[1].str();
    }

    std::regex gender_regex("\"gender\":\"([^\"]+)\"");
    if (std::regex_search(html, match, gender_regex)) {
        profile.extra_data["gender"] = match[1].str();
    }

    return profile;
}

}
}
