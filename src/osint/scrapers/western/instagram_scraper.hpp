#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class InstagramScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::INSTAGRAM; }
    std::string get_platform_name() const override { return "Instagram"; }
    std::string get_base_url() const override { return "https://www.instagram.com"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;

private:
    PlatformProfile parse_profile_page(const std::string& html, const std::string& username);
    std::string extract_json_from_script(const std::string& html);
};

}
}
