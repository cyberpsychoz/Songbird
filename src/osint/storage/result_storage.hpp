#pragma once

#include "../data_models.hpp"
#include <vector>
#include <string>
#include <optional>

namespace songbird {
namespace osint {

class ResultStorage {
public:
    ResultStorage();
    explicit ResultStorage(const std::string& storage_path);

    void set_storage_path(const std::string& path);

    void save(const SearchResult& result);
    std::optional<SearchResult> load(const std::string& id);
    std::vector<SearchResult> load_all();
    std::vector<SearchResult> search_by_query(const std::string& query);

    bool remove(const std::string& id);
    void clear();

    size_t count() const;
    std::vector<std::string> list_ids() const;

    bool load_from_disk();
    bool save_to_disk();

private:
    std::string storage_path_ = ".osint_history.json";
    std::vector<SearchResult> results_;

    std::string generate_id();
};

}
}
