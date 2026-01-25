#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class RedditScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::REDDIT; }
    std::string get_platform_name() const override { return "Reddit"; }
    std::string get_base_url() const override { return "https://www.reddit.com"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;

private:
    std::vector<Post> fetch_recent_posts(const std::string& username);
};

}
}
