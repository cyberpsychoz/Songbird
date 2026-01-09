#include "context_manager.hpp"
#include "utils/utils.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <regex>

namespace songbird::context {

ContextManager::ContextManager(const std::filesystem::path& project_root)
    : project_root_(std::filesystem::absolute(project_root)) {

    ignored_dirs_ = {
        ".git", "node_modules", "__pycache__", ".venv", "venv",
        "build", "dist", "target", ".idea", ".vscode", "vendor",
        "cmake-build-debug", "cmake-build-release", ".cache"
    };

    ignored_files_ = {
        ".DS_Store", "Thumbs.db", "*.pyc", "*.pyo", "*.class",
        "*.o", "*.obj", "*.exe", "*.dll", "*.so", "*.dylib"
    };

    language_map_ = {
        {".cpp", "cpp"}, {".hpp", "cpp"}, {".c", "c"}, {".h", "c"},
        {".cc", "cpp"}, {".hh", "cpp"}, {".cxx", "cpp"}, {".hxx", "cpp"},
        {".py", "python"}, {".pyi", "python"},
        {".js", "javascript"}, {".jsx", "javascript"},
        {".ts", "typescript"}, {".tsx", "typescript"},
        {".rs", "rust"}, {".go", "go"}, {".java", "java"},
        {".rb", "ruby"}, {".php", "php"}, {".swift", "swift"},
        {".kt", "kotlin"}, {".scala", "scala"}, {".cs", "csharp"},
        {".lua", "lua"}, {".sh", "bash"}, {".bash", "bash"},
        {".zsh", "zsh"}, {".fish", "fish"},
        {".sql", "sql"}, {".html", "html"}, {".css", "css"},
        {".scss", "scss"}, {".sass", "sass"}, {".less", "less"},
        {".json", "json"}, {".yaml", "yaml"}, {".yml", "yaml"},
        {".xml", "xml"}, {".toml", "toml"}, {".ini", "ini"},
        {".md", "markdown"}, {".rst", "rst"}, {".txt", "text"}
    };
}

void ContextManager::scan_project() {
    context_.files.clear();
    context_.languages.clear();
    context_.dependencies.clear();

    detect_project_type();
    detect_build_system();
    scan_directory(project_root_);

    std::set<std::string> lang_set;
    for (const auto& file : context_.files) {
        if (!file.language.empty()) {
            lang_set.insert(file.language);
        }
    }
    context_.languages = std::vector<std::string>(lang_set.begin(), lang_set.end());

    std::ostringstream ss;
    ss << "Project: " << context_.project_type << "\n";
    ss << "Build system: " << context_.build_system << "\n";
    ss << "Languages: ";
    for (size_t i = 0; i < context_.languages.size(); ++i) {
        ss << context_.languages[i];
        if (i < context_.languages.size() - 1) ss << ", ";
    }
    ss << "\nTotal files: " << context_.files.size();
    context_.structure_summary = ss.str();
}

void ContextManager::detect_project_type() {
    if (std::filesystem::exists(project_root_ / "CMakeLists.txt")) {
        context_.project_type = "cmake-cpp";
    } else if (std::filesystem::exists(project_root_ / "Cargo.toml")) {
        context_.project_type = "rust";
    } else if (std::filesystem::exists(project_root_ / "package.json")) {
        context_.project_type = "node";
    } else if (std::filesystem::exists(project_root_ / "pyproject.toml") ||
               std::filesystem::exists(project_root_ / "setup.py")) {
        context_.project_type = "python";
    } else if (std::filesystem::exists(project_root_ / "go.mod")) {
        context_.project_type = "go";
    } else if (std::filesystem::exists(project_root_ / "pom.xml") ||
               std::filesystem::exists(project_root_ / "build.gradle")) {
        context_.project_type = "java";
    } else {
        context_.project_type = "unknown";
    }
}

void ContextManager::detect_build_system() {
    if (std::filesystem::exists(project_root_ / "CMakeLists.txt")) {
        context_.build_system = "cmake";
        context_.config_files["cmake"] = utils::read_file(project_root_ / "CMakeLists.txt");
    }
    if (std::filesystem::exists(project_root_ / "Makefile")) {
        context_.build_system = "make";
    }
    if (std::filesystem::exists(project_root_ / "package.json")) {
        context_.build_system = "npm";
        context_.config_files["package.json"] = utils::read_file(project_root_ / "package.json");
    }
    if (std::filesystem::exists(project_root_ / "Cargo.toml")) {
        context_.build_system = "cargo";
        context_.config_files["Cargo.toml"] = utils::read_file(project_root_ / "Cargo.toml");
    }
    if (std::filesystem::exists(project_root_ / "pyproject.toml")) {
        context_.config_files["pyproject.toml"] = utils::read_file(project_root_ / "pyproject.toml");
    }
}

void ContextManager::scan_directory(const std::filesystem::path& dir) {
    if (!std::filesystem::exists(dir)) return;

    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (should_ignore(entry.path())) continue;

        if (entry.is_directory()) {
            scan_directory(entry.path());
        } else if (entry.is_regular_file()) {
            if (!utils::is_binary_file(entry.path())) {
                auto info = analyze_file(entry.path());
                if (!info.language.empty() || info.path.extension() == ".txt") {
                    context_.files.push_back(info);
                }
            }
        }
    }
}

bool ContextManager::should_ignore(const std::filesystem::path& path) const {
    std::string name = path.filename().string();

    if (ignored_dirs_.count(name) > 0) return true;

    for (const auto& pattern : ignored_files_) {
        if (pattern[0] == '*') {
            std::string ext = pattern.substr(1);
            if (name.length() >= ext.length() &&
                name.substr(name.length() - ext.length()) == ext) {
                return true;
            }
        } else if (name == pattern) {
            return true;
        }
    }
    return false;
}

FileInfo ContextManager::analyze_file(const std::filesystem::path& path) const {
    FileInfo info;
    info.path = std::filesystem::relative(path, project_root_);
    info.language = detect_language(path);
    info.size = std::filesystem::file_size(path);

    std::string content = utils::read_file(path);
    info.lines = std::count(content.begin(), content.end(), '\n') + 1;

    if (info.size < 100000) {
        info.symbols = extract_symbols(content, info.language);
        info.imports = extract_imports(content, info.language);
        info.summary = summarize_file(content, info.language);
    }

    return info;
}

std::string ContextManager::detect_language(const std::filesystem::path& path) const {
    std::string ext = path.extension().string();
    auto it = language_map_.find(ext);
    return it != language_map_.end() ? it->second : "";
}

std::vector<std::string> ContextManager::extract_symbols(const std::string& content,
                                                          const std::string& language) const {
    std::vector<std::string> symbols;

    std::vector<std::pair<std::string, std::regex>> patterns;

    if (language == "cpp" || language == "c") {
        patterns.emplace_back("class", std::regex(R"(class\s+(\w+))"));
        patterns.emplace_back("struct", std::regex(R"(struct\s+(\w+))"));
        patterns.emplace_back("function", std::regex(R"((\w+)\s*\([^)]*\)\s*(?:const)?\s*(?:override)?\s*\{)"));
    } else if (language == "python") {
        patterns.emplace_back("class", std::regex(R"(class\s+(\w+))"));
        patterns.emplace_back("def", std::regex(R"(def\s+(\w+))"));
    } else if (language == "javascript" || language == "typescript") {
        patterns.emplace_back("class", std::regex(R"(class\s+(\w+))"));
        patterns.emplace_back("function", std::regex(R"(function\s+(\w+))"));
        patterns.emplace_back("const", std::regex(R"(const\s+(\w+)\s*=)"));
    } else if (language == "rust") {
        patterns.emplace_back("fn", std::regex(R"(fn\s+(\w+))"));
        patterns.emplace_back("struct", std::regex(R"(struct\s+(\w+))"));
        patterns.emplace_back("impl", std::regex(R"(impl\s+(\w+))"));
    } else if (language == "go") {
        patterns.emplace_back("func", std::regex(R"(func\s+(\w+))"));
        patterns.emplace_back("type", std::regex(R"(type\s+(\w+))"));
    }

    for (const auto& [type, pattern] : patterns) {
        std::sregex_iterator it(content.begin(), content.end(), pattern);
        std::sregex_iterator end;
        while (it != end) {
            if ((*it).size() > 1) {
                symbols.push_back(type + ":" + (*it)[1].str());
            }
            ++it;
        }
    }

    return symbols;
}

std::vector<std::string> ContextManager::extract_imports(const std::string& content,
                                                          const std::string& language) const {
    std::vector<std::string> imports;
    std::regex pattern;

    if (language == "cpp" || language == "c") {
        pattern = std::regex(R"(#include\s*[<"]([^>"]+)[>"])");
    } else if (language == "python") {
        pattern = std::regex(R"((?:from\s+(\S+)\s+)?import\s+(\S+))");
    } else if (language == "javascript" || language == "typescript") {
        pattern = std::regex(R"(import\s+.*\s+from\s+['"]([^'"]+)['"])");
    } else if (language == "rust") {
        pattern = std::regex(R"(use\s+(\S+);)");
    } else if (language == "go") {
        pattern = std::regex(R"DELIM(import\s+(?:\([\s\S]*?\)|"([^"]+)"))DELIM");
    } else {
        return imports;
    }

    std::sregex_iterator it(content.begin(), content.end(), pattern);
    std::sregex_iterator end;
    while (it != end) {
        for (size_t i = 1; i < (*it).size(); ++i) {
            if ((*it)[i].matched) {
                imports.push_back((*it)[i].str());
                break;
            }
        }
        ++it;
    }

    return imports;
}

std::string ContextManager::summarize_file(const std::string& content,
                                            const std::string& language) const {
    std::ostringstream ss;
    auto lines = utils::split(content, '\n');

    size_t preview_lines = std::min(lines.size(), size_t(20));
    for (size_t i = 0; i < preview_lines; ++i) {
        std::string line = utils::trim(lines[i]);
        if (line.empty()) continue;
        if (language == "python" && (line[0] == '#' || line.substr(0, 3) == "\"\"\"")) {
            ss << line << "\n";
        } else if ((language == "cpp" || language == "c" || language == "javascript") &&
                   (line.substr(0, 2) == "//" || line.substr(0, 2) == "/*")) {
            ss << line << "\n";
        }
    }

    return ss.str();
}

void ContextManager::add_file_to_context(const std::filesystem::path& path) {
    auto abs_path = std::filesystem::absolute(path);
    if (!std::filesystem::exists(abs_path)) return;

    remove_file_from_context(path);

    if (!utils::is_binary_file(abs_path)) {
        auto info = analyze_file(abs_path);
        context_.files.push_back(info);
    }
}

void ContextManager::remove_file_from_context(const std::filesystem::path& path) {
    auto rel_path = std::filesystem::relative(path, project_root_);
    context_.files.erase(
        std::remove_if(context_.files.begin(), context_.files.end(),
            [&rel_path](const FileInfo& f) { return f.path == rel_path; }),
        context_.files.end()
    );
}

std::string ContextManager::get_context_prompt() const {
    std::ostringstream ss;
    ss << "=== PROJECT CONTEXT ===\n";
    ss << context_.structure_summary << "\n\n";

    ss << "=== PROJECT STRUCTURE ===\n";
    for (const auto& line : get_project_structure()) {
        ss << line << "\n";
    }

    ss << "\n=== KEY FILES ===\n";
    for (const auto& [name, content] : context_.config_files) {
        ss << "--- " << name << " ---\n";
        if (content.length() > 2000) {
            ss << content.substr(0, 2000) << "\n...[truncated]\n";
        } else {
            ss << content << "\n";
        }
    }

    return ss.str();
}

std::string ContextManager::get_file_context(const std::filesystem::path& path) const {
    auto rel_path = std::filesystem::relative(path, project_root_);
    for (const auto& file : context_.files) {
        if (file.path == rel_path) {
            std::ostringstream ss;
            ss << "File: " << file.path.string() << "\n";
            ss << "Language: " << file.language << "\n";
            ss << "Lines: " << file.lines << "\n";

            if (!file.symbols.empty()) {
                ss << "Symbols: ";
                for (size_t i = 0; i < std::min(file.symbols.size(), size_t(10)); ++i) {
                    ss << file.symbols[i];
                    if (i < file.symbols.size() - 1) ss << ", ";
                }
                ss << "\n";
            }

            if (!file.imports.empty()) {
                ss << "Imports: ";
                for (size_t i = 0; i < std::min(file.imports.size(), size_t(10)); ++i) {
                    ss << file.imports[i];
                    if (i < file.imports.size() - 1) ss << ", ";
                }
                ss << "\n";
            }

            ss << "\n--- Content ---\n";
            ss << utils::read_file(project_root_ / path);
            return ss.str();
        }
    }
    return "";
}

double ContextManager::calculate_relevance(const FileInfo& file, const std::string& query) const {
    double score = 0.0;
    std::string lower_query = query;
    std::transform(lower_query.begin(), lower_query.end(), lower_query.begin(), ::tolower);

    std::string path_str = file.path.string();
    std::transform(path_str.begin(), path_str.end(), path_str.begin(), ::tolower);

    if (path_str.find(lower_query) != std::string::npos) {
        score += 10.0;
    }

    for (const auto& symbol : file.symbols) {
        std::string lower_symbol = symbol;
        std::transform(lower_symbol.begin(), lower_symbol.end(), lower_symbol.begin(), ::tolower);
        if (lower_symbol.find(lower_query) != std::string::npos) {
            score += 5.0;
        }
    }

    auto query_words = utils::split(lower_query, ' ');
    for (const auto& word : query_words) {
        if (word.length() < 3) continue;
        if (path_str.find(word) != std::string::npos) {
            score += 2.0;
        }
    }

    return score;
}

std::string ContextManager::get_relevant_context(const std::string& query, int max_files) const {
    std::vector<std::pair<double, const FileInfo*>> scored_files;

    for (const auto& file : context_.files) {
        double score = calculate_relevance(file, query);
        if (score > 0) {
            scored_files.emplace_back(score, &file);
        }
    }

    std::sort(scored_files.begin(), scored_files.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });

    std::ostringstream ss;
    ss << "=== RELEVANT FILES FOR: " << query << " ===\n\n";

    int count = 0;
    for (const auto& [score, file] : scored_files) {
        if (count >= max_files) break;
        ss << get_file_context(file->path) << "\n\n";
        ++count;
    }

    return ss.str();
}

std::vector<std::filesystem::path> ContextManager::find_related_files(
    const std::filesystem::path& path) const {

    std::vector<std::filesystem::path> related;
    auto rel_path = std::filesystem::relative(path, project_root_);

    FileInfo target_info;
    for (const auto& file : context_.files) {
        if (file.path == rel_path) {
            target_info = file;
            break;
        }
    }

    for (const auto& file : context_.files) {
        if (file.path == rel_path) continue;

        for (const auto& import : target_info.imports) {
            std::string file_str = file.path.string();
            if (file_str.find(import) != std::string::npos) {
                related.push_back(file.path);
                break;
            }
        }
    }

    return related;
}

std::vector<std::string> ContextManager::get_project_structure() const {
    std::vector<std::string> structure;
    std::map<std::string, std::vector<std::string>> dir_files;

    for (const auto& file : context_.files) {
        std::string dir = file.path.parent_path().string();
        if (dir.empty()) dir = ".";
        dir_files[dir].push_back(file.path.filename().string());
    }

    for (const auto& [dir, files] : dir_files) {
        structure.push_back(dir + "/");
        for (const auto& f : files) {
            structure.push_back("  " + f);
        }
    }

    return structure;
}

void ContextManager::save_context_cache() const {
    auto cache_path = project_root_ / ".songbird_cache.json";
    nlohmann::json j = to_json();
    std::ofstream file(cache_path);
    file << j.dump(2);
}

bool ContextManager::load_context_cache() {
    auto cache_path = project_root_ / ".songbird_cache.json";
    if (!std::filesystem::exists(cache_path)) return false;

    try {
        std::string content = utils::read_file(cache_path);
        auto j = nlohmann::json::parse(content);
        from_json(j);
        return true;
    } catch (...) {
        return false;
    }
}

nlohmann::json ContextManager::to_json() const {
    nlohmann::json j;
    j["project_type"] = context_.project_type;
    j["build_system"] = context_.build_system;
    j["languages"] = context_.languages;

    nlohmann::json files_json = nlohmann::json::array();
    for (const auto& file : context_.files) {
        nlohmann::json fj;
        fj["path"] = file.path.string();
        fj["language"] = file.language;
        fj["lines"] = file.lines;
        fj["size"] = file.size;
        fj["symbols"] = file.symbols;
        fj["imports"] = file.imports;
        files_json.push_back(fj);
    }
    j["files"] = files_json;

    return j;
}

void ContextManager::from_json(const nlohmann::json& j) {
    context_.project_type = j.value("project_type", "");
    context_.build_system = j.value("build_system", "");
    context_.languages = j.value("languages", std::vector<std::string>{});

    context_.files.clear();
    for (const auto& fj : j["files"]) {
        FileInfo info;
        info.path = fj["path"].get<std::string>();
        info.language = fj.value("language", "");
        info.lines = fj.value("lines", size_t(0));
        info.size = fj.value("size", size_t(0));
        info.symbols = fj.value("symbols", std::vector<std::string>{});
        info.imports = fj.value("imports", std::vector<std::string>{});
        context_.files.push_back(info);
    }
}

}
