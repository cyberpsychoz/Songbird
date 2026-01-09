#pragma once

#include <string>
#include <vector>
#include <map>
#include <set>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace songbird::context {

struct FileInfo {
    std::filesystem::path path;
    std::string language;
    size_t lines;
    size_t size;
    std::string summary;
    std::vector<std::string> symbols;
    std::vector<std::string> imports;
    std::vector<std::string> exports;
};

struct ProjectContext {
    std::string project_type;
    std::vector<std::string> languages;
    std::map<std::string, std::string> config_files;
    std::vector<FileInfo> files;
    std::map<std::string, std::string> dependencies;
    std::string build_system;
    std::string structure_summary;
};

class ContextManager {
public:
    explicit ContextManager(const std::filesystem::path& project_root);

    void scan_project();
    void add_file_to_context(const std::filesystem::path& path);
    void remove_file_from_context(const std::filesystem::path& path);

    std::string get_context_prompt() const;
    std::string get_file_context(const std::filesystem::path& path) const;
    std::string get_relevant_context(const std::string& query, int max_files = 5) const;

    std::vector<std::filesystem::path> find_related_files(const std::filesystem::path& path) const;
    std::vector<std::string> get_project_structure() const;
    const ProjectContext& get_project_context() const { return context_; }

    void save_context_cache() const;
    bool load_context_cache();

    nlohmann::json to_json() const;
    void from_json(const nlohmann::json& j);

private:
    std::filesystem::path project_root_;
    ProjectContext context_;
    std::set<std::string> ignored_dirs_;
    std::set<std::string> ignored_files_;
    std::map<std::string, std::string> language_map_;

    void detect_project_type();
    void detect_build_system();
    void scan_directory(const std::filesystem::path& dir);
    FileInfo analyze_file(const std::filesystem::path& path) const;
    std::string detect_language(const std::filesystem::path& path) const;
    std::vector<std::string> extract_symbols(const std::string& content, const std::string& language) const;
    std::vector<std::string> extract_imports(const std::string& content, const std::string& language) const;
    bool should_ignore(const std::filesystem::path& path) const;
    std::string summarize_file(const std::string& content, const std::string& language) const;
    double calculate_relevance(const FileInfo& file, const std::string& query) const;
};

}
