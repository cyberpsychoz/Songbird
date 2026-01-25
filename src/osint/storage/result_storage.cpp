#include "result_storage.hpp"
#include <fstream>
#include <chrono>
#include <random>
#include <algorithm>

namespace songbird {
namespace osint {

ResultStorage::ResultStorage() {
    load_from_disk();
}

ResultStorage::ResultStorage(const std::string& storage_path)
    : storage_path_(storage_path) {
    load_from_disk();
}

void ResultStorage::set_storage_path(const std::string& path) {
    storage_path_ = path;
    load_from_disk();
}

std::string ResultStorage::generate_id() {
    auto now = std::chrono::system_clock::now();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);

    std::ostringstream ss;
    ss << std::hex << millis;
    for (int i = 0; i < 4; ++i) {
        ss << std::hex << dis(gen);
    }
    return ss.str();
}

void ResultStorage::save(const SearchResult& result) {
    SearchResult r = result;
    if (r.id.empty()) {
        r.id = generate_id();
    }

    if (r.timestamp.empty()) {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::tm* tm = std::localtime(&time);
        std::ostringstream ss;
        ss << std::put_time(tm, "%Y-%m-%d %H:%M:%S");
        r.timestamp = ss.str();
    }

    auto it = std::find_if(results_.begin(), results_.end(),
        [&r](const SearchResult& existing) {
            return existing.id == r.id;
        });

    if (it != results_.end()) {
        *it = r;
    } else {
        results_.push_back(r);
    }

    save_to_disk();
}

std::optional<SearchResult> ResultStorage::load(const std::string& id) {
    auto it = std::find_if(results_.begin(), results_.end(),
        [&id](const SearchResult& r) {
            return r.id == id;
        });

    if (it != results_.end()) {
        return *it;
    }
    return std::nullopt;
}

std::vector<SearchResult> ResultStorage::load_all() {
    return results_;
}

std::vector<SearchResult> ResultStorage::search_by_query(const std::string& query) {
    std::vector<SearchResult> matches;
    std::string lower_query = query;
    std::transform(lower_query.begin(), lower_query.end(), lower_query.begin(), ::tolower);

    for (const auto& result : results_) {
        std::string lower_result_query = result.query;
        std::transform(lower_result_query.begin(), lower_result_query.end(),
                       lower_result_query.begin(), ::tolower);

        if (lower_result_query.find(lower_query) != std::string::npos) {
            matches.push_back(result);
        }
    }

    return matches;
}

bool ResultStorage::remove(const std::string& id) {
    auto it = std::find_if(results_.begin(), results_.end(),
        [&id](const SearchResult& r) {
            return r.id == id;
        });

    if (it != results_.end()) {
        results_.erase(it);
        save_to_disk();
        return true;
    }
    return false;
}

void ResultStorage::clear() {
    results_.clear();
    save_to_disk();
}

size_t ResultStorage::count() const {
    return results_.size();
}

std::vector<std::string> ResultStorage::list_ids() const {
    std::vector<std::string> ids;
    ids.reserve(results_.size());
    for (const auto& result : results_) {
        ids.push_back(result.id);
    }
    return ids;
}

bool ResultStorage::load_from_disk() {
    std::ifstream file(storage_path_);
    if (!file) {
        return false;
    }

    try {
        nlohmann::json json;
        file >> json;

        results_.clear();
        if (json.contains("results") && json["results"].is_array()) {
            for (const auto& j : json["results"]) {
                results_.push_back(SearchResult::from_json(j));
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool ResultStorage::save_to_disk() {
    std::ofstream file(storage_path_);
    if (!file) {
        return false;
    }

    try {
        nlohmann::json json;
        nlohmann::json results_array = nlohmann::json::array();

        for (const auto& result : results_) {
            results_array.push_back(result.to_json());
        }

        json["results"] = results_array;
        json["version"] = "1.0";
        json["count"] = results_.size();

        file << json.dump(2);
        return true;
    } catch (...) {
        return false;
    }
}

}
}
