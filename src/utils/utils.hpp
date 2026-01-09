#pragma once

#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace songbird::utils {

std::string read_file(const std::filesystem::path& path);
bool write_file(const std::filesystem::path& path, const std::string& content);
std::vector<std::string> split(const std::string& str, char delimiter);
std::string trim(const std::string& str);
std::string exec_command(const std::string& cmd);
std::vector<std::filesystem::path> glob_files(const std::filesystem::path& root,
                                               const std::vector<std::string>& extensions);
std::string get_file_extension(const std::filesystem::path& path);
bool is_binary_file(const std::filesystem::path& path);
std::string colorize(const std::string& text, const std::string& color);

namespace colors {
    const std::string RESET = "\033[0m";
    const std::string RED = "\033[31m";
    const std::string GREEN = "\033[32m";
    const std::string YELLOW = "\033[33m";
    const std::string BLUE = "\033[34m";
    const std::string MAGENTA = "\033[35m";
    const std::string CYAN = "\033[36m";
    const std::string BOLD = "\033[1m";
}

}
