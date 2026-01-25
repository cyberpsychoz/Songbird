#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <csignal>
#include <regex>
#include <iomanip>
#include <memory>

#ifdef _WIN32
#include <windows.h>
#undef ERROR
#endif

#include "version.hpp"
#include "cli/cli.hpp"
#include "ollama/ollama_client.hpp"
#include "git/git_manager.hpp"
#include "context/context_manager.hpp"
#include "tasks/task_processor.hpp"
#include "utils/utils.hpp"
#include "osint/osint_engine.hpp"

namespace fs = std::filesystem;

struct AppState {
    songbird::ollama::OllamaClient ollama;
    songbird::context::ContextManager* context;
    songbird::git::GitManager* git;
    songbird::tasks::TaskProcessor task_processor;
    songbird::cli::CLI cli;
    std::unique_ptr<songbird::osint::OsintEngine> osint;
    std::string current_model;
    fs::path project_root;
    std::vector<songbird::ollama::Message> chat_history;
    bool auto_commit = false;
    bool auto_push = false;
    bool streaming = true;
};

static AppState* g_state = nullptr;

void signal_handler(int) {
    std::cout << "\n";
    songbird::cli::CLI::print_info("Interrupted. Use 'exit' to quit.");
}

void setup_commands(AppState& state) {
    state.cli.register_command({
        "help", "Show available commands", {"h", "?"},
        [&state](const std::vector<std::string>&) {
            state.cli.print_help();
        }
    });

    state.cli.register_command({
        "models", "List available Ollama models", {"list-models", "lm"},
        [&state](const std::vector<std::string>&) {
            auto models = state.ollama.list_models();
            if (models.empty()) {
                songbird::cli::CLI::print_error("No models found. Is Ollama running?");
                return;
            }
            std::vector<std::vector<std::string>> rows;
            for (const auto& m : models) {
                rows.push_back({m.name, std::to_string(m.size / 1024 / 1024) + " MB"});
            }
            songbird::cli::CLI::print_table(rows, {"Model", "Size"});
        }
    });

    state.cli.register_command({
        "model", "Select model to use", {"use", "m"},
        [&state](const std::vector<std::string>& args) {
            auto models = state.ollama.list_models();
            std::vector<std::string> names;
            for (const auto& m : models) names.push_back(m.name);

            if (args.empty()) {
                if (state.current_model.empty()) {
                    songbird::cli::CLI::print_info("No model selected. Use 'model <name>' or select from list.");
                } else {
                    songbird::cli::CLI::print_info("Current model: " + state.current_model);
                }

                if (!models.empty()) {
                    int choice = songbird::cli::CLI::select_option("Select model:", names);
                    if (choice >= 0) {
                        state.current_model = names[choice];
                        state.cli.set_model(state.current_model);
                        songbird::cli::CLI::print_success("Model set to: " + state.current_model);
                    }
                }
                return;
            }

            std::string model_name = args[0];
            try {
                int idx = std::stoi(model_name);
                if (idx >= 1 && idx <= static_cast<int>(names.size())) {
                    model_name = names[idx - 1];
                }
            } catch (...) {}

            state.current_model = model_name;
            state.cli.set_model(state.current_model);
            songbird::cli::CLI::print_success("Model set to: " + state.current_model);
        }
    });

    state.cli.register_command({
        "chat", "Chat with the model", {"c", "ask"},
        [&state](const std::vector<std::string>& args) {
            if (state.current_model.empty()) {
                songbird::cli::CLI::print_error("No model selected. Use 'model' command first.");
                return;
            }

            std::string prompt;
            if (args.empty()) {
                prompt = songbird::cli::CLI::read_line("You: ");
            } else {
                for (const auto& a : args) prompt += a + " ";
            }

            if (prompt.empty()) return;

            state.chat_history.push_back({"user", prompt});

            std::string context_prompt = state.context->get_context_prompt();

            std::cout << "\nAssistant: " << std::flush;
            if (state.streaming) {
                state.ollama.chat_stream(
                    state.current_model,
                    state.chat_history,
                    [](const std::string& chunk) {
                        std::cout << chunk << std::flush;
                    },
                    context_prompt
                );
            } else {
                std::string response = state.ollama.chat(
                    state.current_model,
                    state.chat_history,
                    context_prompt
                );
                std::cout << response;
            }
            std::cout << "\n\n";
        }
    });

    state.cli.register_command({
        "clear-chat", "Clear chat history", {"cc"},
        [&state](const std::vector<std::string>&) {
            state.chat_history.clear();
            songbird::cli::CLI::print_success("Chat history cleared");
        }
    });

    state.cli.register_command({
        "scan", "Scan project for context", {"refresh", "index"},
        [&state](const std::vector<std::string>&) {
            songbird::cli::CLI::print_info("Scanning project...");
            state.context->scan_project();
            state.context->save_context_cache();
            auto ctx = state.context->get_project_context();
            songbird::cli::CLI::print_success("Scanned " + std::to_string(ctx.files.size()) + " files");
            songbird::cli::CLI::print_info("Project type: " + ctx.project_type);
            songbird::cli::CLI::print_info("Build system: " + ctx.build_system);
        }
    });

    state.cli.register_command({
        "context", "Show current context", {"ctx"},
        [&state](const std::vector<std::string>&) {
            std::cout << state.context->get_context_prompt() << "\n";
        }
    });

    state.cli.register_command({
        "structure", "Show project structure", {"tree", "ls"},
        [&state](const std::vector<std::string>&) {
            auto structure = state.context->get_project_structure();
            for (const auto& line : structure) {
                std::cout << line << "\n";
            }
        }
    });

    state.cli.register_command({
        "status", "Show git status", {"gs"},
        [&state](const std::vector<std::string>&) {
            if (!state.git->is_git_repo()) {
                songbird::cli::CLI::print_error("Not a git repository");
                return;
            }
            songbird::cli::CLI::print_info("Branch: " + state.git->current_branch());
            auto files = state.git->status();
            if (files.empty()) {
                songbird::cli::CLI::print_info("Working tree clean");
            } else {
                std::vector<std::vector<std::string>> rows;
                for (const auto& f : files) {
                    std::string status;
                    status += f.index_status;
                    status += f.worktree_status;
                    rows.push_back({status, f.path});
                }
                songbird::cli::CLI::print_table(rows, {"Status", "File"});
            }
        }
    });

    state.cli.register_command({
        "diff", "Show git diff", {"gd"},
        [&state](const std::vector<std::string>& args) {
            std::string file = args.empty() ? "" : args[0];
            std::cout << state.git->diff(file) << "\n";
        }
    });

    state.cli.register_command({
        "commit", "Commit changes with AI message", {"gc"},
        [&state](const std::vector<std::string>& args) {
            if (!state.git->is_git_repo()) {
                songbird::cli::CLI::print_error("Not a git repository");
                return;
            }

            auto changed = state.git->changed_files();
            if (changed.empty()) {
                songbird::cli::CLI::print_info("No changes to commit");
                return;
            }

            std::string message;
            if (!args.empty()) {
                for (const auto& a : args) message += a + " ";
                message = songbird::utils::trim(message);
            } else if (state.current_model.empty()) {
                message = songbird::cli::CLI::read_line("Commit message: ");
            } else {
                songbird::cli::CLI::print_info("Generating commit message...");
                std::string diff = state.git->diff();
                std::string prompt = "Generate a concise git commit message for these changes. "
                                   "Follow conventional commits format. "
                                   "Changed files:\n";
                for (const auto& f : changed) prompt += "- " + f + "\n";
                prompt += "\nDiff:\n" + diff.substr(0, 3000);
                prompt += "\n\nRespond with ONLY the commit message, no explanation.";

                std::vector<songbird::ollama::Message> msgs = {{"user", prompt}};
                message = state.ollama.chat(state.current_model, msgs);
                message = songbird::utils::trim(message);

                std::cout << "Generated message: " << message << "\n";
                if (!songbird::cli::CLI::confirm("Use this message?")) {
                    message = songbird::cli::CLI::read_line("Enter message: ");
                }
            }

            if (message.empty()) {
                songbird::cli::CLI::print_error("Commit message cannot be empty");
                return;
            }

            state.git->add_all();
            if (state.git->commit(message)) {
                songbird::cli::CLI::print_success("Committed: " + message);
            } else {
                songbird::cli::CLI::print_error("Commit failed");
            }
        }
    });

    state.cli.register_command({
        "push", "Push to remote", {"gp"},
        [&state](const std::vector<std::string>&) {
            songbird::cli::CLI::print_info("Pushing...");
            if (state.git->push()) {
                songbird::cli::CLI::print_success("Pushed to remote");
            } else {
                songbird::cli::CLI::print_error("Push failed");
            }
        }
    });

    state.cli.register_command({
        "pull", "Pull from remote", {"gl"},
        [&state](const std::vector<std::string>&) {
            songbird::cli::CLI::print_info("Pulling...");
            if (state.git->pull()) {
                songbird::cli::CLI::print_success("Pulled from remote");
            } else {
                songbird::cli::CLI::print_error("Pull failed");
            }
        }
    });

    state.cli.register_command({
        "tasks", "Load and show tasks from file", {"t"},
        [&state](const std::vector<std::string>& args) {
            fs::path task_file = args.empty()
                ? state.project_root / "tasks.txt"
                : fs::path(args[0]);

            if (!fs::exists(task_file)) {
                songbird::cli::CLI::print_error("Task file not found: " + task_file.string());
                return;
            }

            auto tasks = state.task_processor.load_tasks(task_file);
            if (tasks.empty()) {
                songbird::cli::CLI::print_info("No tasks found");
                return;
            }

            std::vector<std::vector<std::string>> rows;
            for (const auto& task : tasks) {
                rows.push_back({
                    std::to_string(task.id),
                    songbird::tasks::TaskProcessor::status_to_string(task.status),
                    songbird::tasks::TaskProcessor::type_to_string(task.type),
                    task.description.substr(0, 50)
                });
            }
            songbird::cli::CLI::print_table(rows, {"ID", "Status", "Type", "Description"});
        }
    });

    state.cli.register_command({
        "run-tasks", "Process tasks from file", {"rt", "process"},
        [&state](const std::vector<std::string>& args) {
            if (state.current_model.empty()) {
                songbird::cli::CLI::print_error("No model selected. Use 'model' command first.");
                return;
            }

            fs::path task_file = args.empty()
                ? state.project_root / "tasks.txt"
                : fs::path(args[0]);

            if (!fs::exists(task_file)) {
                songbird::cli::CLI::print_error("Task file not found: " + task_file.string());
                return;
            }

            auto tasks = state.task_processor.load_tasks(task_file);
            if (tasks.empty()) {
                songbird::cli::CLI::print_info("No tasks to process");
                return;
            }

            songbird::cli::CLI::print_info("Processing " + std::to_string(tasks.size()) + " tasks...");

            std::string context_prompt = state.context->get_context_prompt();

            auto llm_callback = [&state, &context_prompt](const std::string& prompt) {
                std::string full_prompt = context_prompt + "\n\n" + prompt;
                std::vector<songbird::ollama::Message> msgs = {{"user", full_prompt}};
                return state.ollama.chat(state.current_model, msgs);
            };

            auto progress_callback = [](const songbird::tasks::Task& task, const std::string& msg) {
                std::cout << "[Task #" << task.id << "] " << msg << "\n";
            };

            state.task_processor.process_all_tasks(tasks, llm_callback, progress_callback);

            fs::path result_file = task_file;
            result_file.replace_extension(".results.json");
            state.task_processor.save_tasks(result_file, tasks);

            songbird::cli::CLI::print_success("Tasks completed. Results saved to: " + result_file.string());
        }
    });

    state.cli.register_command({
        "read", "Read and show file content", {"cat", "show"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: read <file>");
                return;
            }
            fs::path file_path = args[0];
            if (!file_path.is_absolute()) {
                file_path = state.project_root / file_path;
            }
            std::string content = songbird::utils::read_file(file_path);
            if (content.empty()) {
                songbird::cli::CLI::print_error("File not found or empty: " + file_path.string());
            } else {
                std::cout << content << "\n";
            }
        }
    });

    state.cli.register_command({
        "edit", "Edit file with AI assistance", {"e"},
        [&state](const std::vector<std::string>& args) {
            if (state.current_model.empty()) {
                songbird::cli::CLI::print_error("No model selected");
                return;
            }
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: edit <file> [instruction]");
                return;
            }

            fs::path file_path = args[0];
            if (!file_path.is_absolute()) {
                file_path = state.project_root / file_path;
            }

            std::string instruction;
            if (args.size() > 1) {
                for (size_t i = 1; i < args.size(); ++i) {
                    instruction += args[i] + " ";
                }
            } else {
                instruction = songbird::cli::CLI::read_line("Instruction: ");
            }

            std::string content = songbird::utils::read_file(file_path);
            std::string prompt = "Edit this file according to the instruction.\n"
                               "Instruction: " + instruction + "\n\n"
                               "Current content:\n```\n" + content + "\n```\n\n"
                               "Respond with ONLY the complete updated file content in a code block.";

            songbird::cli::CLI::print_info("Generating edit...");

            std::vector<songbird::ollama::Message> msgs = {{"user", prompt}};
            std::string response = state.ollama.chat(state.current_model, msgs);

            std::regex code_block(R"(```(?:\w+)?\n?([\s\S]*?)```)");
            std::smatch match;
            std::string new_content;
            if (std::regex_search(response, match, code_block)) {
                new_content = match[1].str();
            } else {
                new_content = response;
            }

            std::cout << "\n--- Preview ---\n" << new_content.substr(0, 500) << "\n...\n";

            if (songbird::cli::CLI::confirm("Apply changes?")) {
                if (songbird::utils::write_file(file_path, new_content)) {
                    songbird::cli::CLI::print_success("File updated: " + file_path.string());
                    state.context->add_file_to_context(file_path);
                } else {
                    songbird::cli::CLI::print_error("Failed to write file");
                }
            }
        }
    });

    state.cli.register_command({
        "generate", "Generate new file with AI", {"gen", "create"},
        [&state](const std::vector<std::string>& args) {
            if (state.current_model.empty()) {
                songbird::cli::CLI::print_error("No model selected");
                return;
            }
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: generate <file> [description]");
                return;
            }

            fs::path file_path = args[0];
            if (!file_path.is_absolute()) {
                file_path = state.project_root / file_path;
            }

            std::string description;
            if (args.size() > 1) {
                for (size_t i = 1; i < args.size(); ++i) {
                    description += args[i] + " ";
                }
            } else {
                description = songbird::cli::CLI::read_line("Description: ");
            }

            std::string context_prompt = state.context->get_context_prompt();
            std::string prompt = context_prompt + "\n\n"
                               "Generate a new file: " + file_path.string() + "\n"
                               "Description: " + description + "\n\n"
                               "Respond with ONLY the file content in a code block.";

            songbird::cli::CLI::print_info("Generating file...");

            std::vector<songbird::ollama::Message> msgs = {{"user", prompt}};
            std::string response = state.ollama.chat(state.current_model, msgs);

            std::regex code_block(R"(```(?:\w+)?\n?([\s\S]*?)```)");
            std::smatch match;
            std::string content;
            if (std::regex_search(response, match, code_block)) {
                content = match[1].str();
            } else {
                content = response;
            }

            std::cout << "\n--- Preview ---\n" << content.substr(0, 500) << "\n...\n";

            if (songbird::cli::CLI::confirm("Create file?")) {
                fs::create_directories(file_path.parent_path());
                if (songbird::utils::write_file(file_path, content)) {
                    songbird::cli::CLI::print_success("File created: " + file_path.string());
                    state.context->add_file_to_context(file_path);
                } else {
                    songbird::cli::CLI::print_error("Failed to write file");
                }
            }
        }
    });

    state.cli.register_command({
        "config", "Show/set configuration", {"cfg"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                std::cout << "Current configuration:\n";
                std::cout << "  model: " << (state.current_model.empty() ? "(none)" : state.current_model) << "\n";
                std::cout << "  project: " << state.project_root.string() << "\n";
                std::cout << "  auto-commit: " << (state.auto_commit ? "on" : "off") << "\n";
                std::cout << "  auto-push: " << (state.auto_push ? "on" : "off") << "\n";
                std::cout << "  streaming: " << (state.streaming ? "on" : "off") << "\n";
                return;
            }

            if (args[0] == "auto-commit") {
                state.auto_commit = args.size() > 1 && args[1] == "on";
                state.task_processor.set_auto_commit(state.auto_commit);
                songbird::cli::CLI::print_success("auto-commit: " + std::string(state.auto_commit ? "on" : "off"));
            } else if (args[0] == "auto-push") {
                state.auto_push = args.size() > 1 && args[1] == "on";
                state.task_processor.set_auto_push(state.auto_push);
                songbird::cli::CLI::print_success("auto-push: " + std::string(state.auto_push ? "on" : "off"));
            } else if (args[0] == "streaming") {
                state.streaming = args.size() > 1 && args[1] == "on";
                songbird::cli::CLI::print_success("streaming: " + std::string(state.streaming ? "on" : "off"));
            }
        }
    });

    state.cli.register_command({
        "dir", "Change working directory", {"cd", "chdir"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_info("Current directory: " + state.project_root.string());
                return;
            }

            fs::path new_path = args[0];
            if (!new_path.is_absolute()) {
                new_path = state.project_root / new_path;
            }
            new_path = fs::absolute(new_path);

            if (!fs::exists(new_path)) {
                songbird::cli::CLI::print_error("Directory not found: " + new_path.string());
                return;
            }
            if (!fs::is_directory(new_path)) {
                songbird::cli::CLI::print_error("Not a directory: " + new_path.string());
                return;
            }

            state.project_root = new_path;
            state.task_processor.set_project_root(new_path);

            delete state.context;
            delete state.git;
            state.context = new songbird::context::ContextManager(new_path);
            state.git = new songbird::git::GitManager(new_path);

            songbird::cli::CLI::print_info("Scanning new directory...");
            state.context->scan_project();
            state.context->save_context_cache();

            auto ctx = state.context->get_project_context();
            songbird::cli::CLI::print_success("Changed to: " + new_path.string());
            songbird::cli::CLI::print_info("Found " + std::to_string(ctx.files.size()) + " files");
            if (state.git->is_git_repo()) {
                songbird::cli::CLI::print_info("Git branch: " + state.git->current_branch());
            }
        }
    });

    state.cli.register_command({
        "clear", "Clear screen", {"cls"},
        [](const std::vector<std::string>&) {
            songbird::cli::CLI::clear_screen();
        }
    });

    state.cli.register_command({
        "analyze", "Run Python context analyzer", {"py-analyze"},
        [&state](const std::vector<std::string>&) {
#ifdef _WIN32
            std::string python_cmd = "python";
#else
            std::string python_cmd = "python3";
#endif
            fs::path script_path = state.project_root / "scripts" / "context_analyzer.py";
            if (!fs::exists(script_path)) {
                fs::path exe_dir = fs::current_path();
                script_path = exe_dir / "scripts" / "context_analyzer.py";
            }
            if (!fs::exists(script_path)) {
                songbird::cli::CLI::print_error("Python analyzer script not found.");
                songbird::cli::CLI::print_info("Expected at: scripts/context_analyzer.py");
                songbird::cli::CLI::print_info("Use 'scan' command for built-in context analysis instead.");
                return;
            }
            std::string cmd = python_cmd + " \"" + script_path.string() + "\" context \"" + state.project_root.string() + "\"";
            std::string result = songbird::utils::exec_command(cmd);
            std::cout << result << "\n";
        }
    });

    state.cli.register_command({
        "osint-username", "OSINT search by username", {"ou", "osint-user"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: osint-username <username>");
                return;
            }

            std::string username = args[0];
            songbird::cli::CLI::print_info("Starting OSINT search for username: " + username);

            state.osint->set_progress_callback([](const std::string& msg) {
                songbird::cli::CLI::print_info(msg);
            });

            state.osint->set_status_callback([](songbird::osint::Platform p, const std::string& msg) {
                std::cout << "  [" << songbird::osint::platform_to_string(p) << "] " << msg << "\n";
            });

            auto result = state.osint->search_username(username);

            std::cout << "\n";
            songbird::cli::CLI::print_success("Search completed!");
            std::cout << "  Platforms searched: " << result.platforms_searched << "\n";
            std::cout << "  Profiles found: " << result.profiles_found << "\n";
            std::cout << "  Duration: " << std::fixed << std::setprecision(2) << result.duration_seconds << "s\n";

            if (!result.report_path.empty()) {
                songbird::cli::CLI::print_success("Report saved: " + result.report_path);
            }

            if (!result.person.llm_summary.empty() && result.person.llm_summary[0] != '[') {
                std::cout << "\nAI Summary:\n" << result.person.llm_summary << "\n";
            }
        }
    });

    state.cli.register_command({
        "osint-email", "OSINT search by email", {"oe"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: osint-email <email>");
                return;
            }

            std::string email = args[0];
            songbird::cli::CLI::print_info("Starting OSINT search for email: " + email);

            state.osint->set_progress_callback([](const std::string& msg) {
                songbird::cli::CLI::print_info(msg);
            });

            state.osint->set_status_callback([](songbird::osint::Platform p, const std::string& msg) {
                std::cout << "  [" << songbird::osint::platform_to_string(p) << "] " << msg << "\n";
            });

            auto result = state.osint->search_email(email);

            std::cout << "\n";
            songbird::cli::CLI::print_success("Search completed!");
            std::cout << "  Platforms searched: " << result.platforms_searched << "\n";
            std::cout << "  Profiles found: " << result.profiles_found << "\n";

            if (!result.report_path.empty()) {
                songbird::cli::CLI::print_success("Report saved: " + result.report_path);
            }
        }
    });

    state.cli.register_command({
        "osint-phone", "OSINT search by phone", {"op"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: osint-phone <phone>");
                return;
            }

            std::string phone = args[0];
            songbird::cli::CLI::print_info("Starting OSINT search for phone: " + phone);

            state.osint->set_progress_callback([](const std::string& msg) {
                songbird::cli::CLI::print_info(msg);
            });

            state.osint->set_status_callback([](songbird::osint::Platform p, const std::string& msg) {
                std::cout << "  [" << songbird::osint::platform_to_string(p) << "] " << msg << "\n";
            });

            auto result = state.osint->search_phone(phone);

            std::cout << "\n";
            songbird::cli::CLI::print_success("Search completed!");
            std::cout << "  Platforms searched: " << result.platforms_searched << "\n";
            std::cout << "  Profiles found: " << result.profiles_found << "\n";

            if (!result.report_path.empty()) {
                songbird::cli::CLI::print_success("Report saved: " + result.report_path);
            }
        }
    });

    state.cli.register_command({
        "osint-name", "OSINT search by name", {"on"},
        [&state](const std::vector<std::string>& args) {
            if (args.empty()) {
                songbird::cli::CLI::print_error("Usage: osint-name <name>");
                return;
            }

            std::string name;
            for (const auto& a : args) {
                if (!name.empty()) name += " ";
                name += a;
            }

            songbird::cli::CLI::print_info("Starting OSINT search for name: " + name);

            state.osint->set_progress_callback([](const std::string& msg) {
                songbird::cli::CLI::print_info(msg);
            });

            state.osint->set_status_callback([](songbird::osint::Platform p, const std::string& msg) {
                std::cout << "  [" << songbird::osint::platform_to_string(p) << "] " << msg << "\n";
            });

            auto result = state.osint->search_name(name);

            std::cout << "\n";
            songbird::cli::CLI::print_success("Search completed!");
            std::cout << "  Platforms searched: " << result.platforms_searched << "\n";
            std::cout << "  Profiles found: " << result.profiles_found << "\n";

            if (!result.report_path.empty()) {
                songbird::cli::CLI::print_success("Report saved: " + result.report_path);
            }
        }
    });

    state.cli.register_command({
        "osint-status", "Check OSINT platform availability", {"os"},
        [&state](const std::vector<std::string>&) {
            songbird::cli::CLI::print_info("Checking platform availability...");

            state.osint->set_status_callback([](songbird::osint::Platform p, const std::string& msg) {
                std::cout << "  [" << songbird::osint::platform_to_string(p) << "] " << msg << "\n";
            });

            auto status = state.osint->check_platform_status();

            std::cout << "\n";
            std::vector<std::vector<std::string>> rows;
            int available = 0;
            for (const auto& [platform, is_available] : status) {
                rows.push_back({
                    songbird::osint::platform_to_string(platform),
                    is_available ? "Available" : "Unavailable"
                });
                if (is_available) available++;
            }

            songbird::cli::CLI::print_table(rows, {"Platform", "Status"});
            songbird::cli::CLI::print_info(std::to_string(available) + "/" +
                                           std::to_string(status.size()) + " platforms available");
        }
    });

    state.cli.register_command({
        "osint-config", "Configure OSINT settings", {"oc"},
        [&state](const std::vector<std::string>& args) {
            auto config = state.osint->get_config();

            if (args.empty()) {
                std::cout << "OSINT Configuration:\n";
                std::cout << "  reports_dir: " << config.reports_dir << "\n";
                std::cout << "  ollama_model: " << config.ollama_model << "\n";
                std::cout << "  enable_llm_analysis: " << (config.enable_llm_analysis ? "on" : "off") << "\n";
                std::cout << "  use_proxies: " << (config.use_proxies ? "on" : "off") << "\n";
                std::cout << "  request_delay: " << config.request_delay_min_ms << "-"
                          << config.request_delay_max_ms << "ms\n";
                std::cout << "  timeout: " << config.timeout_seconds << "s\n";
                std::cout << "\nEnabled platforms:\n";
                for (auto p : state.osint->get_enabled_platforms()) {
                    std::cout << "  - " << songbird::osint::platform_to_string(p) << "\n";
                }
                return;
            }

            if (args.size() >= 2) {
                if (args[0] == "llm") {
                    config.enable_llm_analysis = (args[1] == "on");
                    state.osint->set_config(config);
                    songbird::cli::CLI::print_success("LLM analysis: " +
                        std::string(config.enable_llm_analysis ? "on" : "off"));
                } else if (args[0] == "model") {
                    config.ollama_model = args[1];
                    state.osint->set_config(config);
                    songbird::cli::CLI::print_success("Ollama model: " + config.ollama_model);
                } else if (args[0] == "proxy") {
                    config.use_proxies = true;
                    config.proxy_url = args[1];
                    state.osint->set_config(config);
                    songbird::cli::CLI::print_success("Proxy enabled: " + config.proxy_url);
                }
            }
        }
    });

    state.cli.register_command({
        "osint-history", "Show OSINT search history", {"oh"},
        [&state](const std::vector<std::string>& args) {
            auto history = state.osint->get_history();

            if (history.empty()) {
                songbird::cli::CLI::print_info("No search history");
                return;
            }

            if (!args.empty() && args[0] == "clear") {
                state.osint->clear_history();
                songbird::cli::CLI::print_success("History cleared");
                return;
            }

            std::vector<std::vector<std::string>> rows;
            for (const auto& result : history) {
                std::string type_str;
                switch (result.type) {
                    case songbird::osint::SearchType::USERNAME: type_str = "username"; break;
                    case songbird::osint::SearchType::EMAIL: type_str = "email"; break;
                    case songbird::osint::SearchType::PHONE: type_str = "phone"; break;
                    case songbird::osint::SearchType::NAME: type_str = "name"; break;
                }
                rows.push_back({
                    result.id.substr(0, 8),
                    type_str,
                    result.query,
                    std::to_string(result.profiles_found),
                    result.timestamp
                });
            }

            songbird::cli::CLI::print_table(rows, {"ID", "Type", "Query", "Found", "Time"});
        }
    });
}

void print_usage() {
    std::cout << "Songbird v" << SONGBIRD_VERSION << " - CLI Agent for Local LLMs\n\n";
    std::cout << "Usage: songbird [options] [project_path]\n\n";
    std::cout << "Options:\n";
    std::cout << "  -m, --model <name>    Set initial model\n";
    std::cout << "  -t, --tasks <file>    Run tasks from file and exit\n";
    std::cout << "  -v, --version         Show version\n";
    std::cout << "  -h, --help            Show this help\n";
    std::cout << "\nExamples:\n";
    std::cout << "  songbird                      Start in current directory\n";
    std::cout << "  songbird /path/to/project     Start in specified directory\n";
    std::cout << "  songbird -m llama3.2 -t tasks.txt    Run tasks with specified model\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#endif

    AppState state;
    g_state = &state;

    std::signal(SIGINT, signal_handler);

    state.project_root = fs::current_path();
    std::string initial_model;
    std::string task_file;
    bool run_and_exit = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage();
            return 0;
        } else if (arg == "-v" || arg == "--version") {
            std::cout << "Songbird v" << SONGBIRD_VERSION << "\n";
            return 0;
        } else if ((arg == "-m" || arg == "--model") && i + 1 < argc) {
            initial_model = argv[++i];
        } else if ((arg == "-t" || arg == "--tasks") && i + 1 < argc) {
            task_file = argv[++i];
            run_and_exit = true;
        } else if (arg[0] != '-') {
            state.project_root = fs::absolute(arg);
        }
    }

    if (!state.ollama.is_available()) {
        songbird::cli::CLI::print_error("Cannot connect to Ollama. Make sure it's running.");
        songbird::cli::CLI::print_info("Start with: ollama serve");
        return 1;
    }

    state.context = new songbird::context::ContextManager(state.project_root);
    state.git = new songbird::git::GitManager(state.project_root);
    state.task_processor.set_project_root(state.project_root);

    if (state.context->load_context_cache()) {
        songbird::cli::CLI::print_info("Loaded context from cache");
    } else {
        songbird::cli::CLI::print_info("Scanning project...");
        state.context->scan_project();
        state.context->save_context_cache();
    }

    if (!initial_model.empty()) {
        state.current_model = initial_model;
        state.cli.set_model(initial_model);
    }

    auto ollama_ptr = std::make_shared<songbird::ollama::OllamaClient>();
    state.osint = std::make_unique<songbird::osint::OsintEngine>(ollama_ptr);
    state.osint->initialize();

    setup_commands(state);

    if (run_and_exit && !task_file.empty()) {
        if (state.current_model.empty()) {
            songbird::cli::CLI::print_error("Model required for task processing. Use -m option.");
            return 1;
        }
        state.cli.run_single("run-tasks " + task_file);
    } else {
        state.cli.set_prompt("songbird> ");
        state.cli.run();
    }

    delete state.context;
    delete state.git;

    return 0;
}
