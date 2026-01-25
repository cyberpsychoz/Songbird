#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class HackernewsScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::HACKERNEWS; }
    std::string get_platform_name() const override { return "Hacker News"; }
    std::string get_base_url() const override { return "https://hacker-news.firebaseio.com/v0"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;
};

}
}
