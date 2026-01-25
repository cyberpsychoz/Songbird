#include "telegram_scraper.hpp"
#include <regex>

namespace songbird {
namespace osint {

bool TelegramScraper::check_availability() {
    auto response = http_get("https://t.me/telegram");
    return response.success && response.status_code == 200;
}

PlatformProfile TelegramScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::TELEGRAM;

    std::string clean_username = username;
    if (clean_username[0] == '@') {
        clean_username = clean_username.substr(1);
    }

    std::string url = "https://t.me/" + HttpClient::url_encode(clean_username);
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.body.find("tgme_page_extra") != std::string::npos &&
        response.body.find("If you have") != std::string::npos) {
        profile.status = ScrapeStatus::NOT_FOUND;
        return profile;
    }

    return parse_profile_page(response.body, clean_username);
}

PlatformProfile TelegramScraper::parse_profile_page(const std::string& html,
                                                     const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::TELEGRAM;
    profile.username = username;
    profile.profile_url = "https://t.me/" + username;
    profile.status = ScrapeStatus::SUCCESS;

    std::regex name_regex("class=\"tgme_page_title\"[^>]*><span[^>]*>([^<]+)</span>");
    std::smatch match;
    if (std::regex_search(html, match, name_regex)) {
        profile.display_name = trim(html_decode(match[1].str()));
    }
    if (profile.display_name.empty()) {
        std::regex title_regex("<title>([^<-]+)");
        if (std::regex_search(html, match, title_regex)) {
            profile.display_name = trim(html_decode(match[1].str()));
        }
    }

    std::regex avatar_regex("class=\"tgme_page_photo_image\"[^>]*style=\"background-image:url\\('([^']+)'\\)\"");
    if (std::regex_search(html, match, avatar_regex)) {
        profile.avatar_url = match[1].str();
    }
    if (profile.avatar_url.empty()) {
        std::regex avatar2("class=\"tgme_page_photo_image\"[^>]*src=\"([^\"]+)\"");
        if (std::regex_search(html, match, avatar2)) {
            profile.avatar_url = match[1].str();
        }
    }

    std::regex bio_regex("class=\"tgme_page_description[^\"]*\"[^>]*>([^<]+)");
    if (std::regex_search(html, match, bio_regex)) {
        profile.bio = trim(strip_html(match[1].str()));
    }

    std::regex members_regex("class=\"tgme_page_extra\"[^>]*>([^<]+)");
    if (std::regex_search(html, match, members_regex)) {
        std::string extra = match[1].str();

        std::regex subscribers_regex("([\\d\\s]+)\\s*(subscribers?|members?|подписчик|участник)");
        if (std::regex_search(extra, match, subscribers_regex)) {
            std::string num = match[1].str();
            num.erase(std::remove_if(num.begin(), num.end(), ::isspace), num.end());
            try {
                profile.followers = std::stoi(num);
            } catch (...) {}
        }

        if (extra.find("channel") != std::string::npos || extra.find("канал") != std::string::npos) {
            profile.extra_data["type"] = "channel";
        } else if (extra.find("group") != std::string::npos || extra.find("группа") != std::string::npos) {
            profile.extra_data["type"] = "group";
        } else if (extra.find("bot") != std::string::npos || extra.find("бот") != std::string::npos) {
            profile.extra_data["type"] = "bot";
        } else {
            profile.extra_data["type"] = "user";
        }
    }

    if (html.find("tgme_page_context_link_wrap") != std::string::npos) {
        profile.extra_data["verified"] = "true";
    }

    return profile;
}

}
}
