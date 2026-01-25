#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class VkScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::VK; }
    std::string get_platform_name() const override { return "VK"; }
    std::string get_base_url() const override { return "https://vk.com"; }

    bool supports_name_search() const override { return true; }

    PlatformProfile search_username(const std::string& username) override;
    PlatformProfile search_name(const std::string& name) override;

    bool check_availability() override;

private:
    PlatformProfile parse_profile_page(const std::string& html, const std::string& username);
    PlatformProfile fetch_via_api(const std::string& screen_name);
};

}
}
