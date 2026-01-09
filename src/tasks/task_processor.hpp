#pragma once

#include <string>
#include <vector>
#include <functional>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace songbird::tasks {

enum class TaskStatus {
    PENDING,
    IN_PROGRESS,
    COMPLETED,
    FAILED,
    SKIPPED
};

enum class TaskType {
    CODE_WRITE,
    CODE_EDIT,
    CODE_REVIEW,
    CREATE_FILE,
    DELETE_FILE,
    GIT_COMMIT,
    GIT_PUSH,
    RUN_COMMAND,
    CUSTOM
};

struct Task {
    int id;
    std::string description;
    TaskType type;
    TaskStatus status;
    std::string target_file;
    std::string details;
    std::vector<std::string> dependencies;
    std::string result;
    std::string error;
};

struct TaskResult {
    bool success;
    std::string output;
    std::vector<std::string> files_modified;
    std::string commit_hash;
};

class TaskProcessor {
public:
    using ProgressCallback = std::function<void(const Task&, const std::string&)>;
    using LLMCallback = std::function<std::string(const std::string&)>;

    TaskProcessor();

    std::vector<Task> load_tasks(const std::filesystem::path& task_file);
    void save_tasks(const std::filesystem::path& task_file, const std::vector<Task>& tasks);

    TaskResult process_task(Task& task, LLMCallback llm_callback);
    void process_all_tasks(std::vector<Task>& tasks, LLMCallback llm_callback,
                           ProgressCallback progress_callback = nullptr);

    void set_project_root(const std::filesystem::path& root);
    void set_auto_commit(bool enabled);
    void set_auto_push(bool enabled);

    static std::string status_to_string(TaskStatus status);
    static TaskStatus string_to_status(const std::string& str);
    static std::string type_to_string(TaskType type);
    static TaskType string_to_type(const std::string& str);

private:
    std::filesystem::path project_root_;
    bool auto_commit_;
    bool auto_push_;

    TaskResult handle_code_write(Task& task, LLMCallback llm_callback);
    TaskResult handle_code_edit(Task& task, LLMCallback llm_callback);
    TaskResult handle_file_create(Task& task, LLMCallback llm_callback);
    TaskResult handle_run_command(Task& task);
    TaskResult handle_git_commit(Task& task, LLMCallback llm_callback);
    TaskResult handle_git_push(Task& task);

    std::string extract_code_block(const std::string& response);
    bool apply_code_changes(const std::string& file_path, const std::string& code);
};

}
