#pragma once

#include "../data_models.hpp"
#include "../http_client.hpp"
#include "../rate_limiter.hpp"
#include <memory>
#include <string>
#include <regex>
#include <thread>

namespace songbird {
namespace osint {

struct ScrapeContext {
    std::shared_ptr<HttpClient> http_client;
    std::shared_ptr<RateLimiter> rate_limiter;
    OsintConfig config;
};

class BaseScraper {
public:
    virtual ~BaseScraper() = default;

    virtual Platform get_platform() const = 0;
    virtual std::string get_platform_name() const = 0;
    virtual std::string get_base_url() const = 0;

    virtual bool supports_username_search() const { return true; }
    virtual bool supports_email_search() const { return false; }
    virtual bool supports_phone_search() const { return false; }
    virtual bool supports_name_search() const { return false; }

    virtual PlatformProfile search_username(const std::string& username) = 0;
    virtual PlatformProfile search_email(const std::string& email) {
        (void)email;
        PlatformProfile p;
        p.platform = get_platform();
        p.status = ScrapeStatus::ERROR;
        p.error_message = "Email search not supported";
        return p;
    }
    virtual PlatformProfile search_phone(const std::string& phone) {
        (void)phone;
        PlatformProfile p;
        p.platform = get_platform();
        p.status = ScrapeStatus::ERROR;
        p.error_message = "Phone search not supported";
        return p;
    }
    virtual PlatformProfile search_name(const std::string& name) {
        (void)name;
        PlatformProfile p;
        p.platform = get_platform();
        p.status = ScrapeStatus::ERROR;
        p.error_message = "Name search not supported";
        return p;
    }

    virtual bool check_availability() = 0;

    void set_context(std::shared_ptr<ScrapeContext> ctx) { context_ = ctx; }

protected:
    std::shared_ptr<ScrapeContext> context_;

    bool wait_for_rate_limit() {
        if (!context_ || !context_->rate_limiter) return true;

        Platform p = get_platform();
        if (!context_->rate_limiter->can_request(p)) {
            int wait_ms = context_->rate_limiter->get_wait_time_ms(p);
            if (wait_ms > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms));
            }
        }
        return context_->rate_limiter->can_request(p);
    }

    void record_request() {
        if (context_ && context_->rate_limiter) {
            context_->rate_limiter->record_request(get_platform());
        }
    }

    void record_rate_limited() {
        if (context_ && context_->rate_limiter) {
            context_->rate_limiter->record_rate_limit(get_platform());
        }
    }

    HttpResponse http_get(const std::string& url) {
        if (!context_ || !context_->http_client) {
            return HttpResponse{};
        }
        wait_for_rate_limit();
        record_request();
        return context_->http_client->get(url);
    }

    static std::string extract_json_value(const std::string& json, const std::string& key) {
        std::string pattern = "\"" + key + "\"\\s*:\\s*";
        std::regex key_regex(pattern);
        std::smatch match;

        if (std::regex_search(json, match, key_regex)) {
            size_t start = match.position() + match.length();
            if (start >= json.length()) return "";

            char first = json[start];
            if (first == '"') {
                size_t end = json.find('"', start + 1);
                while (end != std::string::npos && json[end - 1] == '\\') {
                    end = json.find('"', end + 1);
                }
                if (end != std::string::npos) {
                    return json.substr(start + 1, end - start - 1);
                }
            } else if (first == '[' || first == '{') {
                int depth = 1;
                char open = first;
                char close = (first == '[') ? ']' : '}';
                size_t i = start + 1;
                while (i < json.length() && depth > 0) {
                    if (json[i] == open) depth++;
                    else if (json[i] == close) depth--;
                    i++;
                }
                return json.substr(start, i - start);
            } else {
                size_t end = json.find_first_of(",}]", start);
                if (end != std::string::npos) {
                    std::string value = json.substr(start, end - start);
                    while (!value.empty() && (value.back() == ' ' || value.back() == '\n' || value.back() == '\r')) {
                        value.pop_back();
                    }
                    return value;
                }
            }
        }
        return "";
    }

    static int extract_json_int(const std::string& json, const std::string& key) {
        std::string value = extract_json_value(json, key);
        if (value.empty() || value == "null") return 0;
        try {
            return std::stoi(value);
        } catch (...) {
            return 0;
        }
    }

    static std::string html_decode(const std::string& str) {
        std::string result = str;
        std::vector<std::pair<std::string, std::string>> entities = {
            {"&amp;", "&"},
            {"&lt;", "<"},
            {"&gt;", ">"},
            {"&quot;", "\""},
            {"&#39;", "'"},
            {"&apos;", "'"},
            {"&#x27;", "'"},
            {"&#x2F;", "/"},
            {"&nbsp;", " "},
            {"\\n", "\n"},
            {"\\r", ""},
            {"\\t", "\t"},
            {"\\/", "/"}
        };

        for (const auto& [entity, replacement] : entities) {
            size_t pos = 0;
            while ((pos = result.find(entity, pos)) != std::string::npos) {
                result.replace(pos, entity.length(), replacement);
                pos += replacement.length();
            }
        }

        std::regex unicode_regex("\\\\u([0-9a-fA-F]{4})");
        std::smatch match;
        std::string temp = result;
        result.clear();
        while (std::regex_search(temp, match, unicode_regex)) {
            result += match.prefix();
            try {
                int code = std::stoi(match[1].str(), nullptr, 16);
                if (code < 128) {
                    result += static_cast<char>(code);
                } else if (code < 2048) {
                    result += static_cast<char>(0xC0 | (code >> 6));
                    result += static_cast<char>(0x80 | (code & 0x3F));
                } else {
                    result += static_cast<char>(0xE0 | (code >> 12));
                    result += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    result += static_cast<char>(0x80 | (code & 0x3F));
                }
            } catch (...) {
                result += match[0];
            }
            temp = match.suffix();
        }
        result += temp;

        return result;
    }

    static std::string strip_html(const std::string& html) {
        std::string result;
        bool in_tag = false;

        for (char c : html) {
            if (c == '<') {
                in_tag = true;
            } else if (c == '>') {
                in_tag = false;
            } else if (!in_tag) {
                result += c;
            }
        }

        return html_decode(result);
    }

    static std::string trim(const std::string& str) {
        size_t start = str.find_first_not_of(" \t\n\r");
        if (start == std::string::npos) return "";
        size_t end = str.find_last_not_of(" \t\n\r");
        return str.substr(start, end - start + 1);
    }
};

}
}
