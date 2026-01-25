#pragma once

#include "data_models.hpp"
#include "http_client.hpp"
#include "rate_limiter.hpp"
#include "scrapers/base_scraper.hpp"
#include "scrapers/scraper_factory.hpp"
#include "analyzers/profile_analyzer.hpp"
#include "reports/report_generator.hpp"
#include "storage/result_storage.hpp"
#include "../ollama/ollama_client.hpp"

#include <memory>
#include <vector>
#include <functional>
#include <atomic>

namespace songbird {
namespace osint {

using StatusCallback = std::function<void(Platform, const std::string&)>;
using ProgressCallback = std::function<void(const std::string&)>;

class OsintEngine {
public:
    OsintEngine();
    explicit OsintEngine(std::shared_ptr<ollama::OllamaClient> ollama);

    void initialize();
    void set_config(const OsintConfig& config);
    OsintConfig get_config() const;

    SearchResult search_username(const std::string& username);
    SearchResult search_email(const std::string& email);
    SearchResult search_phone(const std::string& phone);
    SearchResult search_name(const std::string& name);

    std::map<Platform, bool> check_platform_status();
    std::vector<Platform> get_enabled_platforms() const;
    void enable_platform(Platform platform, bool enabled = true);

    void set_status_callback(StatusCallback callback);
    void set_progress_callback(ProgressCallback callback);

    std::string generate_report(const SearchResult& result);
    std::string generate_json(const SearchResult& result);

    std::vector<SearchResult> get_history() const;
    std::optional<SearchResult> get_result(const std::string& id) const;
    void clear_history();

    void cancel();
    bool is_running() const;

private:
    void init_scrapers();
    Person search_all_platforms(const std::string& query, SearchType type);
    void analyze_person(Person& person);

    std::shared_ptr<ScrapeContext> context_;
    std::shared_ptr<ollama::OllamaClient> ollama_;
    std::unique_ptr<ProfileAnalyzer> analyzer_;
    std::unique_ptr<ReportGenerator> report_generator_;
    std::unique_ptr<ResultStorage> storage_;

    OsintConfig config_;
    std::vector<std::unique_ptr<BaseScraper>> scrapers_;

    StatusCallback status_callback_;
    ProgressCallback progress_callback_;
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> running_{false};

    void report_status(Platform platform, const std::string& message);
    void report_progress(const std::string& message);

    std::string get_timestamp();
};

}
}
