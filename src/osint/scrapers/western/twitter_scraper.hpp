#pragma once

#include "../base_scraper.hpp"

namespace songbird {
namespace osint {

class TwitterScraper : public BaseScraper {
public:
    Platform get_platform() const override { return Platform::TWITTER; }
    std::string get_platform_name() const override { return "Twitter/X"; }
    std::string get_base_url() const override { return "https://nitter.net"; }

    PlatformProfile search_username(const std::string& username) override;

    bool check_availability() override;

    void set_nitter_instance(const std::string& instance) { nitter_instance_ = instance; }

private:
    std::string nitter_instance_ = "nitter.net";
    std::vector<std::string> nitter_instances_ = {
        "nitter.net",
        "nitter.privacydev.net",
        "nitter.poast.org",
        "nitter.1d4.us"
    };

    std::string find_working_instance();
    PlatformProfile parse_nitter_html(const std::string& html, const std::string& username);
    std::string extract_between(const std::string& html, const std::string& start, const std::string& end);
};

}
}
