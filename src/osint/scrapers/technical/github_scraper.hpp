#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class GithubScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::GITHUB; }
    std::string get_platform_name() const override { return "GitHub"; }
    std::string get_base_url() const override { return "https://api.github.com"; }

    bool supports_email_search() const override { return true; }
    bool supports_name_search() const override { return true; }

    PlatformProfile search_username(const std::string& username) override;
    PlatformProfile search_email(const std::string& email) override;
    PlatformProfile search_name(const std::string& name) override;

    bool check_availability() override;

private:
    PlatformProfile parse_user_response(const std::string& json);
    std::vector<Post> fetch_recent_repos(const std::string& username);
};

}
}
