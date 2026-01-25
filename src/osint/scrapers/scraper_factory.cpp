#include "scraper_factory.hpp"
#include "technical/github_scraper.hpp"
#include "technical/gitlab_scraper.hpp"
#include "technical/stackoverflow_scraper.hpp"
#include "technical/hackernews_scraper.hpp"
#include "technical/devto_scraper.hpp"
#include "western/reddit_scraper.hpp"
#include "western/twitter_scraper.hpp"
#include "western/instagram_scraper.hpp"
#include "western/linkedin_scraper.hpp"
#include "russian/vk_scraper.hpp"
#include "russian/telegram_scraper.hpp"
#include "russian/ok_scraper.hpp"

namespace songbird {
namespace osint {

ScraperFactory& ScraperFactory::instance() {
    static ScraperFactory factory;
    return factory;
}

void ScraperFactory::register_scraper(Platform platform, ScraperCreator creator) {
    creators_[platform] = std::move(creator);
}

std::unique_ptr<BaseScraper> ScraperFactory::create(Platform platform) {
    auto it = creators_.find(platform);
    if (it != creators_.end()) {
        return it->second();
    }
    return nullptr;
}

std::vector<std::unique_ptr<BaseScraper>> ScraperFactory::create_all() {
    std::vector<std::unique_ptr<BaseScraper>> scrapers;
    for (const auto& [platform, creator] : creators_) {
        scrapers.push_back(creator());
    }
    return scrapers;
}

std::vector<std::unique_ptr<BaseScraper>> ScraperFactory::create_for_platforms(
    const std::vector<Platform>& platforms) {
    std::vector<std::unique_ptr<BaseScraper>> scrapers;
    for (Platform p : platforms) {
        auto scraper = create(p);
        if (scraper) {
            scrapers.push_back(std::move(scraper));
        }
    }
    return scrapers;
}

bool ScraperFactory::has_scraper(Platform platform) const {
    return creators_.find(platform) != creators_.end();
}

std::vector<Platform> ScraperFactory::get_available_platforms() const {
    std::vector<Platform> platforms;
    for (const auto& [platform, _] : creators_) {
        platforms.push_back(platform);
    }
    return platforms;
}

void ScraperFactory::register_all_scrapers() {
    auto& factory = instance();

    factory.register_scraper(Platform::GITHUB, []() {
        return std::make_unique<GithubScraper>();
    });

    factory.register_scraper(Platform::GITLAB, []() {
        return std::make_unique<GitlabScraper>();
    });

    factory.register_scraper(Platform::STACKOVERFLOW, []() {
        return std::make_unique<StackoverflowScraper>();
    });

    factory.register_scraper(Platform::HACKERNEWS, []() {
        return std::make_unique<HackernewsScraper>();
    });

    factory.register_scraper(Platform::DEVTO, []() {
        return std::make_unique<DevtoScraper>();
    });

    factory.register_scraper(Platform::REDDIT, []() {
        return std::make_unique<RedditScraper>();
    });

    factory.register_scraper(Platform::TWITTER, []() {
        return std::make_unique<TwitterScraper>();
    });

    factory.register_scraper(Platform::INSTAGRAM, []() {
        return std::make_unique<InstagramScraper>();
    });

    factory.register_scraper(Platform::LINKEDIN, []() {
        return std::make_unique<LinkedinScraper>();
    });

    factory.register_scraper(Platform::VK, []() {
        return std::make_unique<VkScraper>();
    });

    factory.register_scraper(Platform::TELEGRAM, []() {
        return std::make_unique<TelegramScraper>();
    });

    factory.register_scraper(Platform::OK, []() {
        return std::make_unique<OkScraper>();
    });
}

}
}
