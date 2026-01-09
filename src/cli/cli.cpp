#include "cli.hpp"
#include "version.hpp"
#include "utils/utils.hpp"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <iomanip>

namespace songbird::cli {

CLI::CLI() : prompt_("songbird> "), running_(false) {}

void CLI::register_command(const Command& cmd) {
    commands_[cmd.name] = cmd;
    for (const auto& alias : cmd.aliases) {
        commands_[alias] = cmd;
    }
}

void CLI::run() {
    running_ = true;
    print_banner();

    while (running_) {
        std::string input = read_line(prompt_);
        if (input.empty()) continue;

        if (input == "exit" || input == "quit" || input == "q") {
            running_ = false;
            break;
        }

        parse_and_execute(input);
    }

    print_info("Goodbye!");
}

void CLI::run_single(const std::string& command_line) {
    parse_and_execute(command_line);
}

void CLI::parse_and_execute(const std::string& input) {
    auto tokens = tokenize(input);
    if (tokens.empty()) return;

    std::string cmd_name = tokens[0];
    std::vector<std::string> args(tokens.begin() + 1, tokens.end());

    auto it = commands_.find(cmd_name);
    if (it != commands_.end()) {
        try {
            it->second.handler(args);
        } catch (const std::exception& e) {
            print_error("Error: " + std::string(e.what()));
        }
    } else {
        print_error("Unknown command: " + cmd_name);
        print_info("Type 'help' for available commands");
    }
}

std::vector<std::string> CLI::tokenize(const std::string& input) const {
    std::vector<std::string> tokens;
    std::string current;
    bool in_quotes = false;
    char quote_char = 0;

    for (size_t i = 0; i < input.length(); ++i) {
        char c = input[i];

        if ((c == '"' || c == '\'') && !in_quotes) {
            in_quotes = true;
            quote_char = c;
        } else if (c == quote_char && in_quotes) {
            in_quotes = false;
            quote_char = 0;
        } else if (c == ' ' && !in_quotes) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current += c;
        }
    }

    if (!current.empty()) {
        tokens.push_back(current);
    }

    return tokens;
}

void CLI::print_help() const {
    std::cout << "\nAvailable commands:\n";
    std::cout << std::string(50, '-') << "\n";

    std::map<std::string, bool> printed;
    for (const auto& [name, cmd] : commands_) {
        if (printed[cmd.name]) continue;
        printed[cmd.name] = true;

        std::cout << utils::colorize(cmd.name, utils::colors::CYAN);
        if (!cmd.aliases.empty()) {
            std::cout << " (";
            for (size_t i = 0; i < cmd.aliases.size(); ++i) {
                std::cout << cmd.aliases[i];
                if (i < cmd.aliases.size() - 1) std::cout << ", ";
            }
            std::cout << ")";
        }
        std::cout << "\n    " << cmd.description << "\n";
    }
    std::cout << std::string(50, '-') << "\n";
}

void CLI::print_banner() const {
    std::cout << utils::colors::CYAN;
    std::cout << R"(
   ____                    _     _         _
  / ___|  ___  _ __   __ _| |__ (_)_ __ __| |
  \___ \ / _ \| '_ \ / _` | '_ \| | '__/ _` |
   ___) | (_) | | | | (_| | |_) | | | | (_| |
  |____/ \___/|_| |_|\__, |_.__/|_|_|  \__,_|
                     |___/
)" << utils::colors::RESET;
    std::cout << "\n  " << utils::colors::YELLOW << "v" << SONGBIRD_VERSION << utils::colors::RESET;
    std::cout << " - CLI Agent for Local LLMs\n";
    std::cout << "  Inspired by Songbird from Cyberpunk 2077\n";
    std::cout << "  Type 'help' for available commands\n\n";
}

void CLI::set_prompt(const std::string& prompt) {
    prompt_ = prompt;
}

void CLI::set_model(const std::string& model) {
    current_model_ = model;
}

std::string CLI::get_model() const {
    return current_model_;
}

void CLI::print_colored(const std::string& text, const std::string& color) {
    std::cout << color << text << utils::colors::RESET;
}

void CLI::print_error(const std::string& msg) {
    std::cout << utils::colors::RED << "[ERROR] " << msg << utils::colors::RESET << "\n";
}

void CLI::print_success(const std::string& msg) {
    std::cout << utils::colors::GREEN << "[OK] " << msg << utils::colors::RESET << "\n";
}

void CLI::print_info(const std::string& msg) {
    std::cout << utils::colors::BLUE << "[INFO] " << msg << utils::colors::RESET << "\n";
}

void CLI::print_warning(const std::string& msg) {
    std::cout << utils::colors::YELLOW << "[WARN] " << msg << utils::colors::RESET << "\n";
}

std::string CLI::read_line(const std::string& prompt) {
    if (!prompt.empty()) {
        std::cout << prompt << std::flush;
    }
    std::string line;
    std::getline(std::cin, line);
    return utils::trim(line);
}

bool CLI::confirm(const std::string& message) {
    std::cout << utils::colors::YELLOW << message << " [y/N]: " << utils::colors::RESET;
    std::string response;
    std::getline(std::cin, response);
    response = utils::trim(response);
    return response == "y" || response == "Y" || response == "yes" || response == "Yes";
}

int CLI::select_option(const std::string& prompt, const std::vector<std::string>& options) {
    std::cout << prompt << "\n";
    for (size_t i = 0; i < options.size(); ++i) {
        std::cout << "  " << utils::colors::CYAN << (i + 1) << utils::colors::RESET
                  << ") " << options[i] << "\n";
    }
    std::cout << "Select [1-" << options.size() << "]: " << std::flush;

    std::string input;
    std::getline(std::cin, input);
    try {
        int choice = std::stoi(input);
        if (choice >= 1 && choice <= static_cast<int>(options.size())) {
            return choice - 1;
        }
    } catch (...) {}

    return -1;
}

void CLI::clear_screen() {
    std::cout << "\033[2J\033[1;1H";
}

void CLI::print_progress(int current, int total, const std::string& message) {
    int bar_width = 40;
    float progress = static_cast<float>(current) / total;
    int pos = static_cast<int>(bar_width * progress);

    std::cout << "\r[";
    for (int i = 0; i < bar_width; ++i) {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }
    std::cout << "] " << int(progress * 100.0) << "% " << message << std::flush;

    if (current == total) std::cout << "\n";
}

void CLI::print_table(const std::vector<std::vector<std::string>>& rows,
                      const std::vector<std::string>& headers) {
    if (rows.empty()) return;

    size_t cols = headers.empty() ? rows[0].size() : headers.size();
    std::vector<size_t> widths(cols, 0);

    for (size_t i = 0; i < headers.size(); ++i) {
        widths[i] = std::max(widths[i], headers[i].length());
    }
    for (const auto& row : rows) {
        for (size_t i = 0; i < std::min(row.size(), cols); ++i) {
            widths[i] = std::max(widths[i], row[i].length());
        }
    }

    auto print_row = [&](const std::vector<std::string>& row, const std::string& color = "") {
        std::cout << "| ";
        for (size_t i = 0; i < cols; ++i) {
            std::string cell = i < row.size() ? row[i] : "";
            if (!color.empty()) std::cout << color;
            std::cout << std::left << std::setw(widths[i]) << cell;
            if (!color.empty()) std::cout << utils::colors::RESET;
            std::cout << " | ";
        }
        std::cout << "\n";
    };

    auto print_separator = [&]() {
        std::cout << "+";
        for (size_t i = 0; i < cols; ++i) {
            std::cout << std::string(widths[i] + 2, '-') << "+";
        }
        std::cout << "\n";
    };

    print_separator();
    if (!headers.empty()) {
        print_row(headers, utils::colors::BOLD);
        print_separator();
    }
    for (const auto& row : rows) {
        print_row(row);
    }
    print_separator();
}

}
