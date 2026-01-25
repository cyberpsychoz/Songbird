#pragma once

#include "../data_models.hpp"
#include <string>
#include <filesystem>

namespace songbird {
namespace osint {

class ReportGenerator {
public:
    ReportGenerator();

    void set_output_dir(const std::string& dir);

    std::string generate_html(const SearchResult& result);
    std::string generate_json(const SearchResult& result);

    std::string save_report(const SearchResult& result);
    std::string save_json(const SearchResult& result);

    std::string get_report_filename(const SearchResult& result) const;

private:
    std::string output_dir_ = "osint_reports";

    std::string render_template(const std::string& tmpl,
                                const std::map<std::string, std::string>& vars);
    std::string render_profiles(const std::vector<PlatformProfile>& profiles);
    std::string render_profile_card(const PlatformProfile& profile);
    std::string render_tags(const std::vector<std::string>& items);
    std::string escape_html(const std::string& str);
    std::string format_timestamp(const std::string& timestamp);
    std::string search_type_to_string(SearchType type);
    std::string generate_report_id();
};

}
}
