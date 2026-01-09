#include "task_processor.hpp"
#include "utils/utils.hpp"
#include "git/git_manager.hpp"
#include <fstream>
#include <sstream>
#include <regex>
#include <iostream>

namespace songbird::tasks {

TaskProcessor::TaskProcessor()
    : project_root_(std::filesystem::current_path())
    , auto_commit_(false)
    , auto_push_(false) {}

void TaskProcessor::set_project_root(const std::filesystem::path& root) {
    project_root_ = root;
}

void TaskProcessor::set_auto_commit(bool enabled) {
    auto_commit_ = enabled;
}

void TaskProcessor::set_auto_push(bool enabled) {
    auto_push_ = enabled;
}

std::vector<Task> TaskProcessor::load_tasks(const std::filesystem::path& task_file) {
    std::vector<Task> tasks;
    std::string content = utils::read_file(task_file);

    if (content.empty()) return tasks;

    if (content[0] == '[' || content[0] == '{') {
        try {
            auto json = nlohmann::json::parse(content);
            int id = 1;
            for (const auto& item : json) {
                Task task;
                task.id = item.value("id", id++);
                task.description = item.value("description", "");
                task.type = string_to_type(item.value("type", "custom"));
                task.status = string_to_status(item.value("status", "pending"));
                task.target_file = item.value("target_file", "");
                task.details = item.value("details", "");
                if (item.contains("dependencies")) {
                    task.dependencies = item["dependencies"].get<std::vector<std::string>>();
                }
                tasks.push_back(task);
            }
            return tasks;
        } catch (...) {}
    }

    std::istringstream iss(content);
    std::string line;
    int id = 1;
    while (std::getline(iss, line)) {
        line = utils::trim(line);
        if (line.empty() || line[0] == '#') continue;

        Task task;
        task.id = id++;
        task.status = TaskStatus::PENDING;

        if (line.substr(0, 2) == "- " || line.substr(0, 2) == "* ") {
            line = line.substr(2);
        } else if (line.length() > 3 && line[0] >= '0' && line[0] <= '9') {
            size_t pos = line.find('.');
            if (pos != std::string::npos && pos < 4) {
                line = utils::trim(line.substr(pos + 1));
            }
        }

        if (line.find("[x]") == 0 || line.find("[X]") == 0) {
            task.status = TaskStatus::COMPLETED;
            line = utils::trim(line.substr(3));
        } else if (line.find("[ ]") == 0) {
            line = utils::trim(line.substr(3));
        }

        size_t file_pos = line.find("file:");
        if (file_pos != std::string::npos) {
            size_t end_pos = line.find(' ', file_pos + 5);
            if (end_pos == std::string::npos) end_pos = line.length();
            task.target_file = line.substr(file_pos + 5, end_pos - file_pos - 5);
        }

        std::string lower_line = line;
        std::transform(lower_line.begin(), lower_line.end(), lower_line.begin(), ::tolower);

        if (lower_line.find("create") != std::string::npos ||
            lower_line.find("write") != std::string::npos ||
            lower_line.find("implement") != std::string::npos) {
            task.type = TaskType::CODE_WRITE;
        } else if (lower_line.find("edit") != std::string::npos ||
                   lower_line.find("modify") != std::string::npos ||
                   lower_line.find("fix") != std::string::npos ||
                   lower_line.find("update") != std::string::npos) {
            task.type = TaskType::CODE_EDIT;
        } else if (lower_line.find("commit") != std::string::npos) {
            task.type = TaskType::GIT_COMMIT;
        } else if (lower_line.find("push") != std::string::npos) {
            task.type = TaskType::GIT_PUSH;
        } else if (lower_line.find("run") != std::string::npos ||
                   lower_line.find("execute") != std::string::npos) {
            task.type = TaskType::RUN_COMMAND;
        } else if (lower_line.find("review") != std::string::npos) {
            task.type = TaskType::CODE_REVIEW;
        } else {
            task.type = TaskType::CUSTOM;
        }

        task.description = line;
        tasks.push_back(task);
    }

    return tasks;
}

void TaskProcessor::save_tasks(const std::filesystem::path& task_file,
                                const std::vector<Task>& tasks) {
    nlohmann::json json = nlohmann::json::array();

    for (const auto& task : tasks) {
        nlohmann::json j;
        j["id"] = task.id;
        j["description"] = task.description;
        j["type"] = type_to_string(task.type);
        j["status"] = status_to_string(task.status);
        j["target_file"] = task.target_file;
        j["details"] = task.details;
        j["result"] = task.result;
        j["error"] = task.error;
        json.push_back(j);
    }

    std::ofstream file(task_file);
    file << json.dump(2);
}

TaskResult TaskProcessor::process_task(Task& task, LLMCallback llm_callback) {
    task.status = TaskStatus::IN_PROGRESS;
    TaskResult result;

    try {
        switch (task.type) {
            case TaskType::CODE_WRITE:
            case TaskType::CREATE_FILE:
                result = handle_code_write(task, llm_callback);
                break;
            case TaskType::CODE_EDIT:
                result = handle_code_edit(task, llm_callback);
                break;
            case TaskType::RUN_COMMAND:
                result = handle_run_command(task);
                break;
            case TaskType::GIT_COMMIT:
                result = handle_git_commit(task, llm_callback);
                break;
            case TaskType::GIT_PUSH:
                result = handle_git_push(task);
                break;
            default:
                result = handle_code_edit(task, llm_callback);
                break;
        }

        if (result.success) {
            task.status = TaskStatus::COMPLETED;
            task.result = result.output;

            if (auto_commit_ && !result.files_modified.empty()) {
                git::GitManager git(project_root_);
                git.add_all();
                git.commit("Task #" + std::to_string(task.id) + ": " + task.description);
            }
        } else {
            task.status = TaskStatus::FAILED;
            task.error = result.output;
        }
    } catch (const std::exception& e) {
        task.status = TaskStatus::FAILED;
        task.error = e.what();
        result.success = false;
        result.output = e.what();
    }

    return result;
}

void TaskProcessor::process_all_tasks(std::vector<Task>& tasks, LLMCallback llm_callback,
                                       ProgressCallback progress_callback) {
    for (auto& task : tasks) {
        if (task.status == TaskStatus::COMPLETED ||
            task.status == TaskStatus::SKIPPED) {
            continue;
        }

        if (progress_callback) {
            progress_callback(task, "Starting task #" + std::to_string(task.id));
        }

        auto result = process_task(task, llm_callback);

        if (progress_callback) {
            std::string msg = result.success
                ? "Completed task #" + std::to_string(task.id)
                : "Failed task #" + std::to_string(task.id) + ": " + result.output;
            progress_callback(task, msg);
        }
    }

    if (auto_push_) {
        git::GitManager git(project_root_);
        git.push();
    }
}

TaskResult TaskProcessor::handle_code_write(Task& task, LLMCallback llm_callback) {
    TaskResult result;

    std::string prompt = "You are a code generator. Your task is to write complete, working code.\n\n";
    prompt += "TASK: " + task.description + "\n";
    if (!task.target_file.empty()) {
        prompt += "TARGET FILE: " + task.target_file + "\n";
        std::string ext = std::filesystem::path(task.target_file).extension().string();
        if (ext == ".cpp" || ext == ".hpp" || ext == ".h" || ext == ".c") {
            prompt += "LANGUAGE: C/C++\n";
        } else if (ext == ".py") {
            prompt += "LANGUAGE: Python\n";
        } else if (ext == ".js" || ext == ".ts") {
            prompt += "LANGUAGE: JavaScript/TypeScript\n";
        }
    }
    if (!task.details.empty()) {
        prompt += "ADDITIONAL DETAILS: " + task.details + "\n";
    }
    prompt += "\nINSTRUCTIONS:\n";
    prompt += "1. Write COMPLETE, WORKING code that fully implements the task\n";
    prompt += "2. Include all necessary imports/includes at the top\n";
    prompt += "3. The code must be production-ready and functional\n";
    prompt += "4. Output ONLY the code inside a markdown code block\n";
    prompt += "5. Do NOT include any explanations, comments about the task, or placeholder text\n";
    prompt += "\nRespond with the complete code now:";

    std::string response = llm_callback(prompt);
    std::string code = extract_code_block(response);

    if (code.empty()) {
        result.success = false;
        result.output = "No code block found in response";
        return result;
    }

    if (!task.target_file.empty()) {
        result.success = apply_code_changes(task.target_file, code);
        if (result.success) {
            result.files_modified.push_back(task.target_file);
            result.output = "Created/updated " + task.target_file;
        } else {
            result.output = "Failed to write file " + task.target_file;
        }
    } else {
        result.success = true;
        result.output = code;
    }

    return result;
}

TaskResult TaskProcessor::handle_code_edit(Task& task, LLMCallback llm_callback) {
    TaskResult result;

    std::string existing_code;
    if (!task.target_file.empty()) {
        auto full_path = project_root_ / task.target_file;
        existing_code = utils::read_file(full_path);
    }

    std::string prompt = "You are a code editor. Your task is to modify existing code according to instructions.\n\n";
    prompt += "TASK: " + task.description + "\n";
    if (!task.target_file.empty()) {
        prompt += "TARGET FILE: " + task.target_file + "\n";
    }
    if (!task.details.empty()) {
        prompt += "ADDITIONAL DETAILS: " + task.details + "\n";
    }
    if (!existing_code.empty()) {
        prompt += "\nCURRENT FILE CONTENT:\n```\n" + existing_code + "\n```\n";
    } else {
        prompt += "\nNOTE: File does not exist yet, create it from scratch.\n";
    }
    prompt += "\nINSTRUCTIONS:\n";
    prompt += "1. Apply the requested changes to the code\n";
    prompt += "2. Output the COMPLETE modified file, not just the changes\n";
    prompt += "3. Preserve all existing functionality that wasn't asked to be changed\n";
    prompt += "4. The code must be production-ready and functional\n";
    prompt += "5. Output ONLY the code inside a markdown code block\n";
    prompt += "6. Do NOT include any explanations or placeholder comments\n";
    prompt += "\nRespond with the complete updated code now:";

    std::string response = llm_callback(prompt);
    std::string code = extract_code_block(response);

    if (code.empty()) {
        result.success = false;
        result.output = "No code block found in response";
        return result;
    }

    if (!task.target_file.empty()) {
        result.success = apply_code_changes(task.target_file, code);
        if (result.success) {
            result.files_modified.push_back(task.target_file);
            result.output = "Updated " + task.target_file;
        } else {
            result.output = "Failed to write file " + task.target_file;
        }
    } else {
        result.success = true;
        result.output = code;
    }

    return result;
}

TaskResult TaskProcessor::handle_run_command(Task& task) {
    TaskResult result;

    std::regex cmd_pattern(R"(run\s*[:`]?\s*(.+))");
    std::smatch match;
    std::string cmd;

    if (std::regex_search(task.description, match, cmd_pattern)) {
        cmd = match[1].str();
    } else {
        cmd = task.details;
    }

    if (cmd.empty()) {
        result.success = false;
        result.output = "No command specified";
        return result;
    }

    std::string full_cmd = "cd \"" + project_root_.string() + "\" && " + cmd;
    result.output = utils::exec_command(full_cmd);
    result.success = true;

    return result;
}

TaskResult TaskProcessor::handle_git_commit(Task& task, LLMCallback llm_callback) {
    TaskResult result;
    git::GitManager git(project_root_);

    std::string message;
    std::regex msg_pattern(R"(commit[:\s]+[\"']?([^\"']+)[\"']?)");
    std::smatch match;

    if (std::regex_search(task.description, match, msg_pattern)) {
        message = match[1].str();
    } else {
        auto changed = git.changed_files();
        if (changed.empty()) {
            result.success = false;
            result.output = "No changes to commit";
            return result;
        }

        std::string diff = git.diff();
        std::string prompt = "Generate a git commit message following conventional commits format.\n\n";
        prompt += "Changed files:\n";
        for (const auto& f : changed) {
            prompt += "- " + f + "\n";
        }
        prompt += "\nDiff (truncated):\n" + diff.substr(0, 3000);
        prompt += "\n\nRules:\n";
        prompt += "1. Use format: type(scope): description\n";
        prompt += "2. Types: feat, fix, docs, style, refactor, test, chore\n";
        prompt += "3. Keep under 72 characters\n";
        prompt += "4. Output ONLY the commit message, nothing else";

        message = llm_callback(prompt);
        message = utils::trim(message);
    }

    git.add_all();
    result.success = git.commit(message);
    result.output = result.success ? "Committed: " + message : "Commit failed";

    return result;
}

TaskResult TaskProcessor::handle_git_push(Task& task) {
    TaskResult result;
    git::GitManager git(project_root_);

    result.success = git.push();
    result.output = result.success ? "Pushed to remote" : "Push failed";

    return result;
}

std::string TaskProcessor::extract_code_block(const std::string& response) {
    std::regex code_block_pattern(R"(```(?:\w+)?\n?([\s\S]*?)```)");
    std::smatch match;

    if (std::regex_search(response, match, code_block_pattern)) {
        return match[1].str();
    }

    return response;
}

bool TaskProcessor::apply_code_changes(const std::string& file_path, const std::string& code) {
    auto full_path = project_root_ / file_path;
    auto parent = full_path.parent_path();

    if (!std::filesystem::exists(parent)) {
        std::filesystem::create_directories(parent);
    }

    return utils::write_file(full_path, code);
}

std::string TaskProcessor::status_to_string(TaskStatus status) {
    switch (status) {
        case TaskStatus::PENDING: return "pending";
        case TaskStatus::IN_PROGRESS: return "in_progress";
        case TaskStatus::COMPLETED: return "completed";
        case TaskStatus::FAILED: return "failed";
        case TaskStatus::SKIPPED: return "skipped";
        default: return "unknown";
    }
}

TaskStatus TaskProcessor::string_to_status(const std::string& str) {
    if (str == "pending") return TaskStatus::PENDING;
    if (str == "in_progress") return TaskStatus::IN_PROGRESS;
    if (str == "completed") return TaskStatus::COMPLETED;
    if (str == "failed") return TaskStatus::FAILED;
    if (str == "skipped") return TaskStatus::SKIPPED;
    return TaskStatus::PENDING;
}

std::string TaskProcessor::type_to_string(TaskType type) {
    switch (type) {
        case TaskType::CODE_WRITE: return "code_write";
        case TaskType::CODE_EDIT: return "code_edit";
        case TaskType::CODE_REVIEW: return "code_review";
        case TaskType::CREATE_FILE: return "file_create";
        case TaskType::DELETE_FILE: return "file_delete";
        case TaskType::GIT_COMMIT: return "git_commit";
        case TaskType::GIT_PUSH: return "git_push";
        case TaskType::RUN_COMMAND: return "run_command";
        case TaskType::CUSTOM: return "custom";
        default: return "custom";
    }
}

TaskType TaskProcessor::string_to_type(const std::string& str) {
    if (str == "code_write") return TaskType::CODE_WRITE;
    if (str == "code_edit") return TaskType::CODE_EDIT;
    if (str == "code_review") return TaskType::CODE_REVIEW;
    if (str == "file_create") return TaskType::CREATE_FILE;
    if (str == "file_delete") return TaskType::DELETE_FILE;
    if (str == "git_commit") return TaskType::GIT_COMMIT;
    if (str == "git_push") return TaskType::GIT_PUSH;
    if (str == "run_command") return TaskType::RUN_COMMAND;
    return TaskType::CUSTOM;
}

}
