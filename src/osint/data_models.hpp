#pragma once

#ifdef _WIN32
#undef ERROR
#endif

#include <string>
#include <vector>
#include <map>
#include <optional>
#include <chrono>
#include <nlohmann/json.hpp>

namespace songbird {
namespace osint {

enum class Platform {
    GITHUB,
    GITLAB,
    STACKOVERFLOW,
    HACKERNEWS,
    DEVTO,
    TWITTER,
    INSTAGRAM,
    LINKEDIN,
    FACEBOOK,
    TIKTOK,
    REDDIT,
    VK,
    TELEGRAM,
    OK,
    MAILRU,
    YANDEX,
    UNKNOWN
};

enum class SearchType {
    USERNAME,
    EMAIL,
    PHONE,
    NAME
};

enum class ScrapeStatus {
    SUCCESS,
    NOT_FOUND,
    RATE_LIMITED,
    BLOCKED,
    ERROR,
    TIMEOUT
};

inline std::string platform_to_string(Platform p) {
    switch (p) {
        case Platform::GITHUB: return "GitHub";
        case Platform::GITLAB: return "GitLab";
        case Platform::STACKOVERFLOW: return "StackOverflow";
        case Platform::HACKERNEWS: return "HackerNews";
        case Platform::DEVTO: return "Dev.to";
        case Platform::TWITTER: return "Twitter/X";
        case Platform::INSTAGRAM: return "Instagram";
        case Platform::LINKEDIN: return "LinkedIn";
        case Platform::FACEBOOK: return "Facebook";
        case Platform::TIKTOK: return "TikTok";
        case Platform::REDDIT: return "Reddit";
        case Platform::VK: return "VK";
        case Platform::TELEGRAM: return "Telegram";
        case Platform::OK: return "OK";
        case Platform::MAILRU: return "Mail.ru";
        case Platform::YANDEX: return "Yandex";
        default: return "Unknown";
    }
}

inline Platform string_to_platform(const std::string& s) {
    static const std::map<std::string, Platform> map = {
        {"github", Platform::GITHUB},
        {"gitlab", Platform::GITLAB},
        {"stackoverflow", Platform::STACKOVERFLOW},
        {"hackernews", Platform::HACKERNEWS},
        {"devto", Platform::DEVTO},
        {"twitter", Platform::TWITTER},
        {"instagram", Platform::INSTAGRAM},
        {"linkedin", Platform::LINKEDIN},
        {"facebook", Platform::FACEBOOK},
        {"tiktok", Platform::TIKTOK},
        {"reddit", Platform::REDDIT},
        {"vk", Platform::VK},
        {"telegram", Platform::TELEGRAM},
        {"ok", Platform::OK},
        {"mailru", Platform::MAILRU},
        {"yandex", Platform::YANDEX}
    };
    std::string lower = s;
    for (auto& c : lower) c = std::tolower(c);
    auto it = map.find(lower);
    return it != map.end() ? it->second : Platform::UNKNOWN;
}

struct SocialLink {
    Platform platform;
    std::string url;
    std::string username;
};

struct Post {
    std::string id;
    std::string content;
    std::string timestamp;
    int likes = 0;
    int comments = 0;
    int shares = 0;
    std::string url;
};

struct PlatformProfile {
    Platform platform;
    ScrapeStatus status = ScrapeStatus::SUCCESS;
    std::string error_message;

    std::string username;
    std::string display_name;
    std::string bio;
    std::string avatar_url;
    std::string profile_url;
    std::string location;
    std::string website;
    std::string email;

    int followers = 0;
    int following = 0;
    int posts_count = 0;

    std::string created_at;
    std::string last_active;

    std::vector<Post> recent_posts;
    std::vector<SocialLink> linked_accounts;
    std::map<std::string, std::string> extra_data;

    nlohmann::json to_json() const {
        nlohmann::json j;
        j["platform"] = platform_to_string(platform);
        j["status"] = static_cast<int>(status);
        j["error_message"] = error_message;
        j["username"] = username;
        j["display_name"] = display_name;
        j["bio"] = bio;
        j["avatar_url"] = avatar_url;
        j["profile_url"] = profile_url;
        j["location"] = location;
        j["website"] = website;
        j["email"] = email;
        j["followers"] = followers;
        j["following"] = following;
        j["posts_count"] = posts_count;
        j["created_at"] = created_at;
        j["last_active"] = last_active;
        j["extra_data"] = extra_data;

        nlohmann::json posts_json = nlohmann::json::array();
        for (const auto& post : recent_posts) {
            posts_json.push_back({
                {"id", post.id},
                {"content", post.content},
                {"timestamp", post.timestamp},
                {"likes", post.likes},
                {"comments", post.comments},
                {"shares", post.shares},
                {"url", post.url}
            });
        }
        j["recent_posts"] = posts_json;

        nlohmann::json links_json = nlohmann::json::array();
        for (const auto& link : linked_accounts) {
            links_json.push_back({
                {"platform", platform_to_string(link.platform)},
                {"url", link.url},
                {"username", link.username}
            });
        }
        j["linked_accounts"] = links_json;

        return j;
    }

    static PlatformProfile from_json(const nlohmann::json& j) {
        PlatformProfile p;
        p.platform = string_to_platform(j.value("platform", "unknown"));
        p.status = static_cast<ScrapeStatus>(j.value("status", 0));
        p.error_message = j.value("error_message", "");
        p.username = j.value("username", "");
        p.display_name = j.value("display_name", "");
        p.bio = j.value("bio", "");
        p.avatar_url = j.value("avatar_url", "");
        p.profile_url = j.value("profile_url", "");
        p.location = j.value("location", "");
        p.website = j.value("website", "");
        p.email = j.value("email", "");
        p.followers = j.value("followers", 0);
        p.following = j.value("following", 0);
        p.posts_count = j.value("posts_count", 0);
        p.created_at = j.value("created_at", "");
        p.last_active = j.value("last_active", "");

        if (j.contains("extra_data") && j["extra_data"].is_object()) {
            p.extra_data = j["extra_data"].get<std::map<std::string, std::string>>();
        }

        if (j.contains("recent_posts") && j["recent_posts"].is_array()) {
            for (const auto& pj : j["recent_posts"]) {
                Post post;
                post.id = pj.value("id", "");
                post.content = pj.value("content", "");
                post.timestamp = pj.value("timestamp", "");
                post.likes = pj.value("likes", 0);
                post.comments = pj.value("comments", 0);
                post.shares = pj.value("shares", 0);
                post.url = pj.value("url", "");
                p.recent_posts.push_back(post);
            }
        }

        if (j.contains("linked_accounts") && j["linked_accounts"].is_array()) {
            for (const auto& lj : j["linked_accounts"]) {
                SocialLink link;
                link.platform = string_to_platform(lj.value("platform", "unknown"));
                link.url = lj.value("url", "");
                link.username = lj.value("username", "");
                p.linked_accounts.push_back(link);
            }
        }

        return p;
    }
};

struct Person {
    std::string id;
    std::string search_query;
    SearchType search_type;

    std::string primary_name;
    std::string primary_username;
    std::string primary_email;
    std::string primary_phone;
    std::string primary_avatar;

    std::vector<std::string> known_names;
    std::vector<std::string> known_usernames;
    std::vector<std::string> known_emails;
    std::vector<std::string> known_phones;
    std::vector<std::string> known_locations;

    std::vector<PlatformProfile> profiles;

    std::string llm_summary;
    std::vector<std::string> interests;
    std::vector<std::string> personality_traits;

    std::string created_at;
    std::string updated_at;

    nlohmann::json to_json() const {
        nlohmann::json j;
        j["id"] = id;
        j["search_query"] = search_query;
        j["search_type"] = static_cast<int>(search_type);
        j["primary_name"] = primary_name;
        j["primary_username"] = primary_username;
        j["primary_email"] = primary_email;
        j["primary_phone"] = primary_phone;
        j["primary_avatar"] = primary_avatar;
        j["known_names"] = known_names;
        j["known_usernames"] = known_usernames;
        j["known_emails"] = known_emails;
        j["known_phones"] = known_phones;
        j["known_locations"] = known_locations;
        j["llm_summary"] = llm_summary;
        j["interests"] = interests;
        j["personality_traits"] = personality_traits;
        j["created_at"] = created_at;
        j["updated_at"] = updated_at;

        nlohmann::json profiles_json = nlohmann::json::array();
        for (const auto& profile : profiles) {
            profiles_json.push_back(profile.to_json());
        }
        j["profiles"] = profiles_json;

        return j;
    }

    static Person from_json(const nlohmann::json& j) {
        Person p;
        p.id = j.value("id", "");
        p.search_query = j.value("search_query", "");
        p.search_type = static_cast<SearchType>(j.value("search_type", 0));
        p.primary_name = j.value("primary_name", "");
        p.primary_username = j.value("primary_username", "");
        p.primary_email = j.value("primary_email", "");
        p.primary_phone = j.value("primary_phone", "");
        p.primary_avatar = j.value("primary_avatar", "");

        if (j.contains("known_names")) p.known_names = j["known_names"].get<std::vector<std::string>>();
        if (j.contains("known_usernames")) p.known_usernames = j["known_usernames"].get<std::vector<std::string>>();
        if (j.contains("known_emails")) p.known_emails = j["known_emails"].get<std::vector<std::string>>();
        if (j.contains("known_phones")) p.known_phones = j["known_phones"].get<std::vector<std::string>>();
        if (j.contains("known_locations")) p.known_locations = j["known_locations"].get<std::vector<std::string>>();
        if (j.contains("interests")) p.interests = j["interests"].get<std::vector<std::string>>();
        if (j.contains("personality_traits")) p.personality_traits = j["personality_traits"].get<std::vector<std::string>>();

        p.llm_summary = j.value("llm_summary", "");
        p.created_at = j.value("created_at", "");
        p.updated_at = j.value("updated_at", "");

        if (j.contains("profiles") && j["profiles"].is_array()) {
            for (const auto& pj : j["profiles"]) {
                p.profiles.push_back(PlatformProfile::from_json(pj));
            }
        }

        return p;
    }

    int successful_profiles() const {
        int count = 0;
        for (const auto& p : profiles) {
            if (p.status == ScrapeStatus::SUCCESS) count++;
        }
        return count;
    }

    void merge_profile_data() {
        for (const auto& profile : profiles) {
            if (profile.status != ScrapeStatus::SUCCESS) continue;

            if (!profile.display_name.empty()) {
                if (primary_name.empty()) primary_name = profile.display_name;
                if (std::find(known_names.begin(), known_names.end(), profile.display_name) == known_names.end()) {
                    known_names.push_back(profile.display_name);
                }
            }

            if (!profile.username.empty()) {
                if (primary_username.empty()) primary_username = profile.username;
                if (std::find(known_usernames.begin(), known_usernames.end(), profile.username) == known_usernames.end()) {
                    known_usernames.push_back(profile.username);
                }
            }

            if (!profile.email.empty()) {
                if (primary_email.empty()) primary_email = profile.email;
                if (std::find(known_emails.begin(), known_emails.end(), profile.email) == known_emails.end()) {
                    known_emails.push_back(profile.email);
                }
            }

            if (!profile.location.empty()) {
                if (std::find(known_locations.begin(), known_locations.end(), profile.location) == known_locations.end()) {
                    known_locations.push_back(profile.location);
                }
            }

            if (primary_avatar.empty() && !profile.avatar_url.empty()) {
                primary_avatar = profile.avatar_url;
            }
        }
    }
};

struct SearchResult {
    std::string id;
    SearchType type;
    std::string query;
    std::string timestamp;
    int platforms_searched = 0;
    int profiles_found = 0;
    double duration_seconds = 0.0;
    Person person;
    std::string report_path;

    nlohmann::json to_json() const {
        nlohmann::json j;
        j["id"] = id;
        j["type"] = static_cast<int>(type);
        j["query"] = query;
        j["timestamp"] = timestamp;
        j["platforms_searched"] = platforms_searched;
        j["profiles_found"] = profiles_found;
        j["duration_seconds"] = duration_seconds;
        j["person"] = person.to_json();
        j["report_path"] = report_path;
        return j;
    }

    static SearchResult from_json(const nlohmann::json& j) {
        SearchResult r;
        r.id = j.value("id", "");
        r.type = static_cast<SearchType>(j.value("type", 0));
        r.query = j.value("query", "");
        r.timestamp = j.value("timestamp", "");
        r.platforms_searched = j.value("platforms_searched", 0);
        r.profiles_found = j.value("profiles_found", 0);
        r.duration_seconds = j.value("duration_seconds", 0.0);
        r.report_path = j.value("report_path", "");
        if (j.contains("person")) {
            r.person = Person::from_json(j["person"]);
        }
        return r;
    }
};

struct OsintConfig {
    bool use_proxies = false;
    std::string proxy_url;
    int request_delay_min_ms = 500;
    int request_delay_max_ms = 2000;
    int max_retries = 3;
    int timeout_seconds = 30;
    std::string reports_dir = "osint_reports";
    std::string storage_file = ".osint_history.json";
    std::string ollama_model = "llama3.2";
    bool enable_llm_analysis = true;
    std::vector<Platform> enabled_platforms;

    nlohmann::json to_json() const {
        nlohmann::json j;
        j["use_proxies"] = use_proxies;
        j["proxy_url"] = proxy_url;
        j["request_delay_min_ms"] = request_delay_min_ms;
        j["request_delay_max_ms"] = request_delay_max_ms;
        j["max_retries"] = max_retries;
        j["timeout_seconds"] = timeout_seconds;
        j["reports_dir"] = reports_dir;
        j["storage_file"] = storage_file;
        j["ollama_model"] = ollama_model;
        j["enable_llm_analysis"] = enable_llm_analysis;

        nlohmann::json platforms_json = nlohmann::json::array();
        for (auto p : enabled_platforms) {
            platforms_json.push_back(platform_to_string(p));
        }
        j["enabled_platforms"] = platforms_json;

        return j;
    }

    static OsintConfig from_json(const nlohmann::json& j) {
        OsintConfig c;
        c.use_proxies = j.value("use_proxies", false);
        c.proxy_url = j.value("proxy_url", "");
        c.request_delay_min_ms = j.value("request_delay_min_ms", 500);
        c.request_delay_max_ms = j.value("request_delay_max_ms", 2000);
        c.max_retries = j.value("max_retries", 3);
        c.timeout_seconds = j.value("timeout_seconds", 30);
        c.reports_dir = j.value("reports_dir", "osint_reports");
        c.storage_file = j.value("storage_file", ".osint_history.json");
        c.ollama_model = j.value("ollama_model", "llama3.2");
        c.enable_llm_analysis = j.value("enable_llm_analysis", true);

        if (j.contains("enabled_platforms") && j["enabled_platforms"].is_array()) {
            for (const auto& pj : j["enabled_platforms"]) {
                c.enabled_platforms.push_back(string_to_platform(pj.get<std::string>()));
            }
        }

        return c;
    }

    static OsintConfig default_config() {
        OsintConfig c;
        c.enabled_platforms = {
            Platform::GITHUB,
            Platform::GITLAB,
            Platform::STACKOVERFLOW,
            Platform::REDDIT,
            Platform::TWITTER,
            Platform::VK,
            Platform::TELEGRAM,
            Platform::HACKERNEWS,
            Platform::DEVTO
        };
        return c;
    }
};

}
}
