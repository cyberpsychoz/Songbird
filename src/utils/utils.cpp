#include "utils.hpp"
#include <fstream>
#include <sstream>
#include <array>
#include <memory>
#include <algorithm>
#include <cstdio>

namespace songbird::utils {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return "";
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool write_file(const std::filesystem::path& path, const std::string& content) {
    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }
    file << content;
    return true;
}

std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string trim(const std::string& str) {
    auto start = std::find_if_not(str.begin(), str.end(), ::isspace);
    auto end = std::find_if_not(str.rbegin(), str.rend(), ::isspace).base();
    return (start < end) ? std::string(start, end) : "";
}

std::string exec_command(const std::string& cmd) {
    std::array<char, 4096> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe) {
        return "";
    }
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

std::vector<std::filesystem::path> glob_files(const std::filesystem::path& root,
                                               const std::vector<std::string>& extensions) {
    std::vector<std::filesystem::path> files;
    if (!std::filesystem::exists(root)) {
        return files;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file()) continue;

        std::string ext = entry.path().extension().string();
        if (extensions.empty()) {
            files.push_back(entry.path());
        } else {
            for (const auto& target_ext : extensions) {
                if (ext == target_ext) {
                    files.push_back(entry.path());
                    break;
                }
            }
        }
    }
    return files;
}

std::string get_file_extension(const std::filesystem::path& path) {
    return path.extension().string();
}

bool is_binary_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return true;

    char buffer[512];
    file.read(buffer, sizeof(buffer));
    auto bytes_read = file.gcount();

    for (std::streamsize i = 0; i < bytes_read; ++i) {
        if (buffer[i] == '\0') {
            return true;
        }
    }
    return false;
}

std::string colorize(const std::string& text, const std::string& color) {
    return color + text + colors::RESET;
}

}
