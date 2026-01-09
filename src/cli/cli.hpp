#pragma once

#include <string>
#include <vector>
#include <functional>
#include <map>

namespace songbird::cli {

struct Command {
    std::string name;
    std::string description;
    std::vector<std::string> aliases;
    std::function<void(const std::vector<std::string>&)> handler;
};

class CLI {
public:
    CLI();

    void register_command(const Command& cmd);
    void run();
    void run_single(const std::string& command_line);

    void print_help() const;
    void print_banner() const;

    void set_prompt(const std::string& prompt);
    void set_model(const std::string& model);
    std::string get_model() const;

    static void print_colored(const std::string& text, const std::string& color);
    static void print_error(const std::string& msg);
    static void print_success(const std::string& msg);
    static void print_info(const std::string& msg);
    static void print_warning(const std::string& msg);

    static std::string read_line(const std::string& prompt = "");
    static bool confirm(const std::string& message);
    static int select_option(const std::string& prompt, const std::vector<std::string>& options);

    static void clear_screen();
    static void print_progress(int current, int total, const std::string& message = "");
    static void print_table(const std::vector<std::vector<std::string>>& rows,
                           const std::vector<std::string>& headers = {});

private:
    std::map<std::string, Command> commands_;
    std::string prompt_;
    std::string current_model_;
    bool running_;

    void parse_and_execute(const std::string& input);
    std::vector<std::string> tokenize(const std::string& input) const;
};

}
