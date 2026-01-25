#include "devto_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool DevtoScraper::check_availability() {
    auto response = http_get("https://dev.to/api/articles?per_page=1");
    return response.success && response.status_code == 200;
}

PlatformProfile DevtoScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::DEVTO;

    std::string url = "https://dev.to/api/users/by_username?url=" +
                      HttpClient::url_encode(username);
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

    try {
        auto json = nlohmann::json::parse(response.body);

        profile.status = ScrapeStatus::SUCCESS;
        profile.username = json.value("username", "");
        profile.display_name = json.value("name", "");
        profile.bio = json.value("summary", "");
        profile.avatar_url = json.value("profile_image", "");
        profile.profile_url = "https://dev.to/" + profile.username;
        profile.location = json.value("location", "");
        profile.website = json.value("website_url", "");

        if (json.contains("twitter_username") && !json["twitter_username"].is_null()) {
            std::string twitter = json["twitter_username"].get<std::string>();
            if (!twitter.empty()) {
                profile.linked_accounts.push_back({
                    Platform::TWITTER,
                    "https://twitter.com/" + twitter,
                    twitter
                });
            }
        }
        if (json.contains("github_username") && !json["github_username"].is_null()) {
            std::string github = json["github_username"].get<std::string>();
            if (!github.empty()) {
                profile.linked_accounts.push_back({
                    Platform::GITHUB,
                    "https://github.com/" + github,
                    github
                });
            }
        }

        if (json.contains("joined_at") && !json["joined_at"].is_null()) {
            profile.created_at = json["joined_at"].get<std::string>();
        }

        profile.recent_posts = fetch_articles(username);
        profile.posts_count = static_cast<int>(profile.recent_posts.size());

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

std::vector<Post> DevtoScraper::fetch_articles(const std::string& username) {
    std::vector<Post> posts;

    std::string url = "https://dev.to/api/articles?username=" +
                      HttpClient::url_encode(username) + "&per_page=5";
    auto response = http_get(url);

    if (!response.success || response.status_code != 200) {
        return posts;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        for (const auto& article : json) {
            Post post;
            post.id = std::to_string(article.value("id", 0));
            post.content = article.value("title", "") + "\n" + article.value("description", "");
            post.timestamp = article.value("published_at", "");
            post.likes = article.value("positive_reactions_count", 0);
            post.comments = article.value("comments_count", 0);
            post.url = article.value("url", "");
            posts.push_back(post);
        }
    } catch (...) {}

    return posts;
}

}
}
