#pragma once

#include "base_scraper.hpp"
#include <map>
#include <functional>
#include <vector>

namespace songbird {
namespace osint {

class ScraperFactory {
public:
    using ScraperCreator = std::function<std::unique_ptr<BaseScraper>()>;

    static ScraperFactory& instance();

    void register_scraper(Platform platform, ScraperCreator creator);
    std::unique_ptr<BaseScraper> create(Platform platform);
    std::vector<std::unique_ptr<BaseScraper>> create_all();
    std::vector<std::unique_ptr<BaseScraper>> create_for_platforms(const std::vector<Platform>& platforms);

    bool has_scraper(Platform platform) const;
    std::vector<Platform> get_available_platforms() const;

    static void register_all_scrapers();

private:
    ScraperFactory() = default;
    std::map<Platform, ScraperCreator> creators_;
};

template<typename T>
class ScraperRegistrar {
public:
    ScraperRegistrar(Platform platform) {
        ScraperFactory::instance().register_scraper(platform, []() {
            return std::make_unique<T>();
        });
    }
};

#define REGISTER_SCRAPER(ScraperClass, PlatformEnum) \
    static ScraperRegistrar<ScraperClass> scraper_registrar_##ScraperClass(PlatformEnum)

}
}
