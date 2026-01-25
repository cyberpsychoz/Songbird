#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class DevtoScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::DEVTO; }
    std::string get_platform_name() const override { return "Dev.to"; }
    std::string get_base_url() const override { return "https://dev.to/api"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;

private:
    std::vector<Post> fetch_articles(const std::string& username);
};

}
}
