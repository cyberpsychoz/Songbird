#include "reddit_scraper.hpp"
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

bool RedditScraper::check_availability() {
    auto response = http_get("https://www.reddit.com/r/popular.json?limit=1");
    return response.success && response.status_code == 200;
}

PlatformProfile RedditScraper::search_username(const std::string& username) {
    PlatformProfile profile;
    profile.platform = Platform::REDDIT;

    std::string url = "https://www.reddit.com/user/" + HttpClient::url_encode(username) + "/about.json";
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

    if (response.status_code == 403) {
        profile.status = ScrapeStatus::BLOCKED;
        profile.error_message = "Account suspended or private";
        return profile;
    }

    try {
        auto json = nlohmann::json::parse(response.body);

        if (!json.contains("data")) {
            profile.status = ScrapeStatus::NOT_FOUND;
            return profile;
        }

        auto data = json["data"];
        profile.status = ScrapeStatus::SUCCESS;
        profile.username = data.value("name", "");
        profile.display_name = data.value("subreddit", nlohmann::json::object()).value("title", profile.username);
        profile.profile_url = "https://www.reddit.com/user/" + profile.username;
        profile.avatar_url = data.value("icon_img", "");

        if (profile.avatar_url.find('?') != std::string::npos) {
            profile.avatar_url = profile.avatar_url.substr(0, profile.avatar_url.find('?'));
        }

        if (data.contains("subreddit") && data["subreddit"].is_object()) {
            auto sub = data["subreddit"];
            if (sub.contains("public_description") && !sub["public_description"].is_null()) {
                profile.bio = sub["public_description"].get<std::string>();
            }
        }

        profile.extra_data["karma_total"] = std::to_string(data.value("total_karma", 0));
        profile.extra_data["karma_link"] = std::to_string(data.value("link_karma", 0));
        profile.extra_data["karma_comment"] = std::to_string(data.value("comment_karma", 0));

        if (data.contains("created_utc")) {
            profile.created_at = std::to_string(static_cast<int64_t>(data["created_utc"].get<double>()));
        }

        profile.extra_data["is_gold"] = data.value("is_gold", false) ? "true" : "false";
        profile.extra_data["is_mod"] = data.value("is_mod", false) ? "true" : "false";
        profile.extra_data["verified"] = data.value("verified", false) ? "true" : "false";

        profile.recent_posts = fetch_recent_posts(username);

    } catch (const std::exception& e) {
        profile.status = ScrapeStatus::ERROR;
        profile.error_message = std::string("Parse error: ") + e.what();
    }

    return profile;
}

std::vector<Post> RedditScraper::fetch_recent_posts(const std::string& username) {
    std::vector<Post> posts;

    std::string url = "https://www.reddit.com/user/" + HttpClient::url_encode(username) +
                      "/submitted.json?limit=5";
    auto response = http_get(url);

    if (!response.success || response.status_code != 200) {
        return posts;
    }

    try {
        auto json = nlohmann::json::parse(response.body);
        if (!json.contains("data") || !json["data"].contains("children")) {
            return posts;
        }

        for (const auto& child : json["data"]["children"]) {
            if (!child.contains("data")) continue;
            auto data = child["data"];

            Post post;
            post.id = data.value("id", "");
            post.content = data.value("title", "");
            if (data.contains("selftext") && !data["selftext"].is_null()) {
                std::string selftext = data["selftext"].get<std::string>();
                if (!selftext.empty() && selftext.length() < 500) {
                    post.content += "\n" + selftext;
                }
            }
            post.timestamp = std::to_string(static_cast<int64_t>(data.value("created_utc", 0.0)));
            post.likes = data.value("ups", 0);
            post.comments = data.value("num_comments", 0);
            post.url = "https://www.reddit.com" + data.value("permalink", "");

            posts.push_back(post);
        }
    } catch (...) {}

    return posts;
}

}
}
