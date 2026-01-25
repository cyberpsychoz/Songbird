#include "osint_engine.hpp"
#include <chrono>
#include <iomanip>
#include <sstream>

namespace songbird {
namespace osint {

OsintEngine::OsintEngine()
    : context_(std::make_shared<ScrapeContext>()),
      report_generator_(std::make_unique<ReportGenerator>()),
      storage_(std::make_unique<ResultStorage>()),
      config_(OsintConfig::default_config()) {}

OsintEngine::OsintEngine(std::shared_ptr<ollama::OllamaClient> ollama)
    : OsintEngine() {
    ollama_ = std::move(ollama);
}

void OsintEngine::initialize() {
    context_->http_client = std::make_shared<HttpClient>();
    context_->rate_limiter = std::make_shared<RateLimiter>();
    context_->config = config_;

    context_->http_client->set_delay_range(
        config_.request_delay_min_ms,
        config_.request_delay_max_ms
    );
    context_->http_client->set_timeout(config_.timeout_seconds);

    if (config_.use_proxies && !config_.proxy_url.empty()) {
        context_->http_client->set_proxy(config_.proxy_url);
    }

    ScraperFactory::register_all_scrapers();
    init_scrapers();

    if (ollama_) {
        analyzer_ = std::make_unique<ProfileAnalyzer>(ollama_);
        analyzer_->set_model(config_.ollama_model);
        if (progress_callback_) {
            analyzer_->set_progress_callback(progress_callback_);
        }
    }

    report_generator_->set_output_dir(config_.reports_dir);
    storage_->set_storage_path(config_.storage_file);
}

void OsintEngine::init_scrapers() {
    scrapers_.clear();

    if (config_.enabled_platforms.empty()) {
        scrapers_ = ScraperFactory::instance().create_all();
    } else {
        scrapers_ = ScraperFactory::instance().create_for_platforms(config_.enabled_platforms);
    }

    for (auto& scraper : scrapers_) {
        scraper->set_context(context_);
    }
}

void OsintEngine::set_config(const OsintConfig& config) {
    config_ = config;
    initialize();
}

OsintConfig OsintEngine::get_config() const {
    return config_;
}

void OsintEngine::set_status_callback(StatusCallback callback) {
    status_callback_ = std::move(callback);
}

void OsintEngine::set_progress_callback(ProgressCallback callback) {
    progress_callback_ = std::move(callback);
    if (analyzer_) {
        analyzer_->set_progress_callback(progress_callback_);
    }
}

void OsintEngine::report_status(Platform platform, const std::string& message) {
    if (status_callback_) {
        status_callback_(platform, message);
    }
}

void OsintEngine::report_progress(const std::string& message) {
    if (progress_callback_) {
        progress_callback_(message);
    }
}

std::string OsintEngine::get_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::tm* tm = std::localtime(&time);
    std::ostringstream ss;
    ss << std::put_time(tm, "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

Person OsintEngine::search_all_platforms(const std::string& query, SearchType type) {
    Person person;
    person.search_query = query;
    person.search_type = type;
    person.created_at = get_timestamp();

    for (auto& scraper : scrapers_) {
        if (cancelled_) break;

        Platform platform = scraper->get_platform();
        report_status(platform, "Searching...");

        PlatformProfile profile;

        try {
            switch (type) {
                case SearchType::USERNAME:
                    if (scraper->supports_username_search()) {
                        profile = scraper->search_username(query);
                    } else {
                        profile.platform = platform;
                        profile.status = ScrapeStatus::ERROR;
                        profile.error_message = "Username search not supported";
                    }
                    break;

                case SearchType::EMAIL:
                    if (scraper->supports_email_search()) {
                        profile = scraper->search_email(query);
                    } else {
                        profile.platform = platform;
                        profile.status = ScrapeStatus::ERROR;
                        profile.error_message = "Email search not supported";
                    }
                    break;

                case SearchType::PHONE:
                    if (scraper->supports_phone_search()) {
                        profile = scraper->search_phone(query);
                    } else {
                        profile.platform = platform;
                        profile.status = ScrapeStatus::ERROR;
                        profile.error_message = "Phone search not supported";
                    }
                    break;

                case SearchType::NAME:
                    if (scraper->supports_name_search()) {
                        profile = scraper->search_name(query);
                    } else {
                        profile.platform = platform;
                        profile.status = ScrapeStatus::ERROR;
                        profile.error_message = "Name search not supported";
                    }
                    break;
            }
        } catch (const std::exception& e) {
            profile.platform = platform;
            profile.status = ScrapeStatus::ERROR;
            profile.error_message = e.what();
        }

        switch (profile.status) {
            case ScrapeStatus::SUCCESS:
                report_status(platform, "Found: @" + profile.username);
                break;
            case ScrapeStatus::NOT_FOUND:
                report_status(platform, "Not found");
                break;
            case ScrapeStatus::RATE_LIMITED:
                report_status(platform, "Rate limited");
                break;
            case ScrapeStatus::BLOCKED:
                report_status(platform, "Blocked");
                break;
            case ScrapeStatus::TIMEOUT:
                report_status(platform, "Timeout");
                break;
            case ScrapeStatus::ERROR:
                report_status(platform, "Error: " + profile.error_message);
                break;
        }

        person.profiles.push_back(profile);
    }

    person.merge_profile_data();
    person.updated_at = get_timestamp();

    return person;
}

void OsintEngine::analyze_person(Person& person) {
    if (!config_.enable_llm_analysis || !analyzer_) {
        return;
    }

    if (!analyzer_->is_available()) {
        person.llm_summary = "[LLM unavailable - Ollama not running]";
        return;
    }

    report_progress("Running LLM analysis...");
    analyzer_->analyze_person(person);
}

SearchResult OsintEngine::search_username(const std::string& username) {
    running_ = true;
    cancelled_ = false;

    auto start_time = std::chrono::steady_clock::now();

    report_progress("Starting username search: " + username);

    Person person = search_all_platforms(username, SearchType::USERNAME);

    if (!cancelled_ && config_.enable_llm_analysis) {
        analyze_person(person);
    }

    auto end_time = std::chrono::steady_clock::now();
    double duration = std::chrono::duration<double>(end_time - start_time).count();

    SearchResult result;
    result.type = SearchType::USERNAME;
    result.query = username;
    result.timestamp = get_timestamp();
    result.platforms_searched = static_cast<int>(scrapers_.size());
    result.profiles_found = person.successful_profiles();
    result.duration_seconds = duration;
    result.person = std::move(person);

    storage_->save(result);

    if (!cancelled_) {
        report_progress("Generating report...");
        result.report_path = report_generator_->save_report(result);
    }

    running_ = false;
    return result;
}

SearchResult OsintEngine::search_email(const std::string& email) {
    running_ = true;
    cancelled_ = false;

    auto start_time = std::chrono::steady_clock::now();

    report_progress("Starting email search: " + email);

    Person person = search_all_platforms(email, SearchType::EMAIL);

    if (!cancelled_ && config_.enable_llm_analysis) {
        analyze_person(person);
    }

    auto end_time = std::chrono::steady_clock::now();
    double duration = std::chrono::duration<double>(end_time - start_time).count();

    SearchResult result;
    result.type = SearchType::EMAIL;
    result.query = email;
    result.timestamp = get_timestamp();
    result.platforms_searched = static_cast<int>(scrapers_.size());
    result.profiles_found = person.successful_profiles();
    result.duration_seconds = duration;
    result.person = std::move(person);

    storage_->save(result);

    if (!cancelled_) {
        report_progress("Generating report...");
        result.report_path = report_generator_->save_report(result);
    }

    running_ = false;
    return result;
}

SearchResult OsintEngine::search_phone(const std::string& phone) {
    running_ = true;
    cancelled_ = false;

    auto start_time = std::chrono::steady_clock::now();

    report_progress("Starting phone search: " + phone);

    Person person = search_all_platforms(phone, SearchType::PHONE);

    if (!cancelled_ && config_.enable_llm_analysis) {
        analyze_person(person);
    }

    auto end_time = std::chrono::steady_clock::now();
    double duration = std::chrono::duration<double>(end_time - start_time).count();

    SearchResult result;
    result.type = SearchType::PHONE;
    result.query = phone;
    result.timestamp = get_timestamp();
    result.platforms_searched = static_cast<int>(scrapers_.size());
    result.profiles_found = person.successful_profiles();
    result.duration_seconds = duration;
    result.person = std::move(person);

    storage_->save(result);

    if (!cancelled_) {
        report_progress("Generating report...");
        result.report_path = report_generator_->save_report(result);
    }

    running_ = false;
    return result;
}

SearchResult OsintEngine::search_name(const std::string& name) {
    running_ = true;
    cancelled_ = false;

    auto start_time = std::chrono::steady_clock::now();

    report_progress("Starting name search: " + name);

    Person person = search_all_platforms(name, SearchType::NAME);

    if (!cancelled_ && config_.enable_llm_analysis) {
        analyze_person(person);
    }

    auto end_time = std::chrono::steady_clock::now();
    double duration = std::chrono::duration<double>(end_time - start_time).count();

    SearchResult result;
    result.type = SearchType::NAME;
    result.query = name;
    result.timestamp = get_timestamp();
    result.platforms_searched = static_cast<int>(scrapers_.size());
    result.profiles_found = person.successful_profiles();
    result.duration_seconds = duration;
    result.person = std::move(person);

    storage_->save(result);

    if (!cancelled_) {
        report_progress("Generating report...");
        result.report_path = report_generator_->save_report(result);
    }

    running_ = false;
    return result;
}

std::map<Platform, bool> OsintEngine::check_platform_status() {
    std::map<Platform, bool> status;

    for (auto& scraper : scrapers_) {
        Platform platform = scraper->get_platform();
        report_status(platform, "Checking...");

        bool available = false;
        try {
            available = scraper->check_availability();
        } catch (...) {
            available = false;
        }

        status[platform] = available;
        report_status(platform, available ? "Available" : "Unavailable");
    }

    return status;
}

std::vector<Platform> OsintEngine::get_enabled_platforms() const {
    std::vector<Platform> platforms;
    for (const auto& scraper : scrapers_) {
        platforms.push_back(scraper->get_platform());
    }
    return platforms;
}

void OsintEngine::enable_platform(Platform platform, bool enabled) {
    if (enabled) {
        bool found = false;
        for (const auto& p : config_.enabled_platforms) {
            if (p == platform) {
                found = true;
                break;
            }
        }
        if (!found) {
            config_.enabled_platforms.push_back(platform);
        }
    } else {
        auto it = std::remove(config_.enabled_platforms.begin(),
                              config_.enabled_platforms.end(), platform);
        config_.enabled_platforms.erase(it, config_.enabled_platforms.end());
    }

    init_scrapers();
}

std::string OsintEngine::generate_report(const SearchResult& result) {
    return report_generator_->save_report(result);
}

std::string OsintEngine::generate_json(const SearchResult& result) {
    return report_generator_->save_json(result);
}

std::vector<SearchResult> OsintEngine::get_history() const {
    return storage_->load_all();
}

std::optional<SearchResult> OsintEngine::get_result(const std::string& id) const {
    return storage_->load(id);
}

void OsintEngine::clear_history() {
    storage_->clear();
}

void OsintEngine::cancel() {
    cancelled_ = true;
}

bool OsintEngine::is_running() const {
    return running_;
}

}
}
