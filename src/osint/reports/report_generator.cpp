#include "report_generator.hpp"
#include "html_template.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <random>
#include <regex>

namespace songbird {
namespace osint {

ReportGenerator::ReportGenerator() {}

void ReportGenerator::set_output_dir(const std::string& dir) {
    output_dir_ = dir;
}

std::string ReportGenerator::escape_html(const std::string& str) {
    std::string result;
    result.reserve(str.size());
    for (char c : str) {
        switch (c) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            case '"': result += "&quot;"; break;
            case '\'': result += "&#39;"; break;
            default: result += c; break;
        }
    }
    return result;
}

std::string ReportGenerator::format_timestamp(const std::string& timestamp) {
    if (timestamp.empty()) return "Unknown";
    return timestamp;
}

std::string ReportGenerator::search_type_to_string(SearchType type) {
    switch (type) {
        case SearchType::USERNAME: return "Username Search";
        case SearchType::EMAIL: return "Email Search";
        case SearchType::PHONE: return "Phone Search";
        case SearchType::NAME: return "Name Search";
        default: return "Search";
    }
}

std::string ReportGenerator::generate_report_id() {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);

    std::ostringstream ss;
    ss << std::hex << time;
    for (int i = 0; i < 8; ++i) {
        ss << std::hex << dis(gen);
    }
    return ss.str();
}

std::string ReportGenerator::render_template(const std::string& tmpl,
                                              const std::map<std::string, std::string>& vars) {
    std::string result = tmpl;

    for (const auto& [key, value] : vars) {
        std::string placeholder = "{{" + key + "}}";
        size_t pos = 0;
        while ((pos = result.find(placeholder, pos)) != std::string::npos) {
            result.replace(pos, placeholder.length(), value);
            pos += value.length();
        }
    }

    std::regex section_regex("\\{\\{#([A-Z_]+)\\}\\}([\\s\\S]*?)\\{\\{/\\1\\}\\}");
    std::smatch match;
    std::string temp = result;
    result.clear();

    while (std::regex_search(temp, match, section_regex)) {
        result += match.prefix();
        std::string section_name = match[1].str();
        std::string section_content = match[2].str();

        auto it = vars.find(section_name);
        if (it != vars.end() && it->second == "true") {
            result += section_content;
        }

        temp = match.suffix();
    }
    result += temp;

    return result;
}

std::string ReportGenerator::render_tags(const std::vector<std::string>& items) {
    std::ostringstream ss;
    for (const auto& item : items) {
        ss << "<span class=\"tag\">" << escape_html(item) << "</span>\n";
    }
    return ss.str();
}

std::string ReportGenerator::render_profile_card(const PlatformProfile& profile) {
    std::map<std::string, std::string> vars;

    vars["PLATFORM"] = platform_to_string(profile.platform);
    vars["USERNAME"] = escape_html(profile.username);
    vars["DISPLAY_NAME"] = escape_html(profile.display_name.empty() ? profile.username : profile.display_name);
    vars["AVATAR"] = profile.avatar_url;
    vars["BIO"] = escape_html(profile.bio);
    vars["LOCATION"] = escape_html(profile.location);
    vars["FOLLOWERS"] = std::to_string(profile.followers);
    vars["FOLLOWING"] = std::to_string(profile.following);
    vars["POSTS"] = std::to_string(profile.posts_count);
    vars["PROFILE_URL"] = profile.profile_url;

    vars["HAS_BIO"] = profile.bio.empty() ? "false" : "true";
    vars["HAS_LOCATION"] = profile.location.empty() ? "false" : "true";
    vars["HAS_LINKS"] = profile.linked_accounts.empty() ? "false" : "true";
    vars["HAS_EXTRA"] = profile.extra_data.empty() ? "false" : "true";

    if (!profile.linked_accounts.empty()) {
        std::ostringstream links;
        for (const auto& link : profile.linked_accounts) {
            links << "<a class=\"linked-account\" href=\"" << link.url
                  << "\" target=\"_blank\">" << platform_to_string(link.platform)
                  << " @" << escape_html(link.username) << "</a>";
        }
        vars["LINKED_ACCOUNTS"] = links.str();
    }

    if (!profile.extra_data.empty()) {
        std::ostringstream extra;
        for (const auto& [key, value] : profile.extra_data) {
            extra << "<div class=\"extra-item\"><div class=\"key\">"
                  << escape_html(key) << "</div><div class=\"value\">"
                  << escape_html(value) << "</div></div>";
        }
        vars["EXTRA_DATA"] = extra.str();
    }

    return render_template(PROFILE_CARD_TEMPLATE, vars);
}

std::string ReportGenerator::render_profiles(const std::vector<PlatformProfile>& profiles) {
    std::ostringstream ss;

    for (const auto& profile : profiles) {
        if (profile.status == ScrapeStatus::SUCCESS) {
            ss << render_profile_card(profile);
        }
    }

    if (ss.str().empty()) {
        ss << "<p style=\"color: var(--text-secondary);\">No profiles found.</p>";
    }

    return ss.str();
}

std::string ReportGenerator::generate_html(const SearchResult& result) {
    std::map<std::string, std::string> vars;

    vars["QUERY"] = escape_html(result.query);
    vars["SEARCH_TYPE"] = search_type_to_string(result.type);
    vars["TIMESTAMP"] = result.timestamp;
    vars["PLATFORMS_SEARCHED"] = std::to_string(result.platforms_searched);
    vars["PROFILES_FOUND"] = std::to_string(result.profiles_found);

    std::ostringstream duration;
    duration << std::fixed << std::setprecision(2) << result.duration_seconds;
    vars["DURATION"] = duration.str();

    vars["REPORT_ID"] = result.id.empty() ? generate_report_id() : result.id;

    vars["HAS_SUMMARY"] = result.person.llm_summary.empty() ? "false" : "true";
    vars["SUMMARY"] = escape_html(result.person.llm_summary);

    vars["HAS_INTERESTS"] = result.person.interests.empty() ? "false" : "true";
    vars["INTERESTS"] = render_tags(result.person.interests);

    vars["HAS_TRAITS"] = result.person.personality_traits.empty() ? "false" : "true";
    vars["TRAITS"] = render_tags(result.person.personality_traits);

    vars["PROFILES"] = render_profiles(result.person.profiles);

    return render_template(HTML_TEMPLATE, vars);
}

std::string ReportGenerator::generate_json(const SearchResult& result) {
    return result.to_json().dump(2);
}

std::string ReportGenerator::get_report_filename(const SearchResult& result) const {
    std::string query = result.query;
    for (char& c : query) {
        if (!std::isalnum(c) && c != '-' && c != '_') {
            c = '_';
        }
    }

    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::tm* tm = std::localtime(&time);

    std::ostringstream ss;
    ss << "osint_" << query << "_"
       << std::put_time(tm, "%Y%m%d_%H%M%S");
    return ss.str();
}

std::string ReportGenerator::save_report(const SearchResult& result) {
    namespace fs = std::filesystem;

    fs::create_directories(output_dir_);

    std::string filename = get_report_filename(result) + ".html";
    std::string filepath = (fs::path(output_dir_) / filename).string();

    std::ofstream file(filepath);
    if (!file) {
        throw std::runtime_error("Cannot create report file: " + filepath);
    }

    file << generate_html(result);
    file.close();

    return filepath;
}

std::string ReportGenerator::save_json(const SearchResult& result) {
    namespace fs = std::filesystem;

    fs::create_directories(output_dir_);

    std::string filename = get_report_filename(result) + ".json";
    std::string filepath = (fs::path(output_dir_) / filename).string();

    std::ofstream file(filepath);
    if (!file) {
        throw std::runtime_error("Cannot create JSON file: " + filepath);
    }

    file << generate_json(result);
    file.close();

    return filepath;
}

}
}
