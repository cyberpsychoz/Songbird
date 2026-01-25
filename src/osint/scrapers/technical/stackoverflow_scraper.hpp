#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class StackoverflowScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::STACKOVERFLOW; }
    std::string get_platform_name() const override { return "Stack Overflow"; }
    std::string get_base_url() const override { return "https://api.stackexchange.com/2.3"; }

    bool supports_name_search() const override { return true; }

    PlatformProfile search_username(const std::string& username) override;
    PlatformProfile search_name(const std::string& name) override;

    bool check_availability() override;

private:
    PlatformProfile parse_user(const nlohmann::json& user);
};

}
}
