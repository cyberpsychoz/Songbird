#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class GitlabScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::GITLAB; }
    std::string get_platform_name() const override { return "GitLab"; }
    std::string get_base_url() const override { return "https://gitlab.com"; }

    bool supports_name_search() const override { return true; }

    PlatformProfile search_username(const std::string& username) override;
    PlatformProfile search_name(const std::string& name) override;

    bool check_availability() override;

private:
    PlatformProfile parse_user_response(const std::string& json);
};

}
}
