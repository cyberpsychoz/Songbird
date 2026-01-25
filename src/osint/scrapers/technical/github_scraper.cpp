#include "github_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool GithubScraper::check_availability() {
    auto response = http_get("https://api.github.com/rate_limit");
    return response.success && response.status_code == 200;
}

PlatformProfile GithubScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::GITHUB;

    std::string url = "https://api.github.com/users/" + username;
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

    if (response.status_code == 403) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    if (response.status_code != 200) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = "HTTP " + std::to_string(response.status_code);
        return profile;
    }

    profile = parse_user_response(response.body);
    profile.recent_posts = fetch_recent_repos(username);

    return profile;
}

PlatformProfile GithubScraper::search_email(const std::string& email) {
    PlatformProfile profile;
    profile.platform = Platform::GITHUB;

    std::string url = "https://api.github.com/search/users?q=" +
                      HttpClient::url_encode(email) + "+in:email";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 403) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        if (json.contains("items") && json["items"].is_array() && !json["items"].empty()) {
            std::string username = json["items"][0]["login"].get<std::string>();
            return search_username(username);
        }
    } catch (...) {}

    profile.status = ScrapeStatus::NOT_FOUND;
    return profile;
}

PlatformProfile GithubScraper::search_name(const std::string& name) {
    PlatformProfile profile;
    profile.platform = Platform::GITHUB;

    std::string url = "https://api.github.com/search/users?q=" +
                      HttpClient::url_encode(name) + "+in:name";
    auto response = http_get(url);

    if (!response.success) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = response.error;
        return profile;
    }

    if (response.status_code == 403) {
        profile.status = ScrapeStatus::RATE_LIMITED;
        record_rate_limited();
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        if (json.contains("items") && json["items"].is_array() && !json["items"].empty()) {
            std::string username = json["items"][0]["login"].get<std::string>();
            return search_username(username);
        }
    } catch (...) {}

    profile.status = ScrapeStatus::NOT_FOUND;
    return profile;
}

PlatformProfile GithubScraper::parse_user_response(const std::string& body) {
    PlatformProfile profile;
    profile.platform = Platform::GITHUB;
    profile.status = ScrapeStatus::SUCCESS;

    try {
        auto json = nlohmann::json::parse(body);

        profile.username = json.value("login", "");
        profile.display_name = json.value("name", "");
        profile.bio = json.value("bio", "");
        profile.avatar_url = json.value("avatar_url", "");
        profile.profile_url = json.value("html_url", "");
        profile.location = json.value("location", "");
        profile.website = json.value("blog", "");
        profile.email = json.value("email", "");
        profile.followers = json.value("followers", 0);
        profile.following = json.value("following", 0);
        profile.posts_count = json.value("public_repos", 0);
        profile.created_at = json.value("created_at", "");

        if (json.contains("company") && !json["company"].is_null()) {
            profile.extra_data["company"] = json["company"].get<std::string>();
        }
        if (json.contains("twitter_username") && !json["twitter_username"].is_null()) {
            std::string twitter = json["twitter_username"].get<std::string>();
            profile.linked_accounts.push_back({
                Platform::TWITTER,
                "https://twitter.com/" + twitter,
                twitter
            });
        }
        if (json.contains("public_gists")) {
            profile.extra_data["public_gists"] = std::to_string(json["public_gists"].get<int>());
        }

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

std::vector<Post> GithubScraper::fetch_recent_repos(const std::string& username) {
    std::vector<Post> posts;

    std::string url = "https://api.github.com/users/" + username +
                      "/repos?sort=updated&per_page=5";
    auto response = http_get(url);

    if (!response.success || response.status_code != 200) {
        return posts;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        for (const auto& repo : json) {
            Post post;
            post.id = std::to_string(repo.value("id", 0));
            post.content = repo.value("name", "") + ": " + repo.value("description", "");
            post.timestamp = repo.value("updated_at", "");
            post.likes = repo.value("stargazers_count", 0);
            post.comments = repo.value("forks_count", 0);
            post.url = repo.value("html_url", "");
            posts.push_back(post);
        }
    } catch (...) {}

    return posts;
}

}
}
