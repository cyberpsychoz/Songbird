#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class TelegramScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::TELEGRAM; }
    std::string get_platform_name() const override { return "Telegram"; }
    std::string get_base_url() const override { return "https://t.me"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;

private:
    PlatformProfile parse_profile_page(const std::string& html, const std::string& username);
};

}
}
