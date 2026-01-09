#include "git_manager.hpp"
#include "utils/utils.hpp"
#include <sstream>
#include <algorithm>

namespace songbird::git {

GitManager::GitManager(const std::filesystem::path& repo_path)
    : repo_path_(std::filesystem::absolute(repo_path)) {}

std::string GitManager::run_git(const std::string& args) const {
#ifdef _WIN32
    std::string cmd = "cd /d \"" + repo_path_.string() + "\" && git " + args + " 2>&1";
#else
    std::string cmd = "cd \"" + repo_path_.string() + "\" && git " + args + " 2>&1";
#endif
    return utils::exec_command(cmd);
}

bool GitManager::run_git_bool(const std::string& args) const {
#ifdef _WIN32
    std::string cmd = "cd /d \"" + repo_path_.string() + "\" && git " + args + " > NUL 2>&1 && echo OK";
#else
    std::string cmd = "cd \"" + repo_path_.string() + "\" && git " + args + " > /dev/null 2>&1 && echo OK";
#endif
    std::string result = utils::exec_command(cmd);
    return result.find("OK") != std::string::npos;
}

bool GitManager::is_git_repo() const {
    return run_git_bool("rev-parse --is-inside-work-tree");
}

std::string GitManager::current_branch() const {
    std::string result = run_git("rev-parse --abbrev-ref HEAD");
    return utils::trim(result);
}

std::vector<std::string> GitManager::list_branches() const {
    std::vector<std::string> branches;
    std::string result = run_git("branch --list --format='%(refname:short)'");
    std::istringstream iss(result);
    std::string line;
    while (std::getline(iss, line)) {
        line = utils::trim(line);
        if (!line.empty()) {
            branches.push_back(line);
        }
    }
    return branches;
}

std::vector<FileStatus> GitManager::status() const {
    std::vector<FileStatus> files;
    std::string result = run_git("status --porcelain");
    std::istringstream iss(result);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.length() >= 3) {
            FileStatus fs;
            fs.index_status = line[0];
            fs.worktree_status = line[1];
            fs.path = line.substr(3);
            files.push_back(fs);
        }
    }
    return files;
}

std::vector<std::string> GitManager::changed_files() const {
    std::vector<std::string> files;
    auto statuses = status();
    for (const auto& s : statuses) {
        files.push_back(s.path);
    }
    return files;
}

std::vector<std::string> GitManager::staged_files() const {
    std::vector<std::string> files;
    std::string result = run_git("diff --cached --name-only");
    std::istringstream iss(result);
    std::string line;
    while (std::getline(iss, line)) {
        line = utils::trim(line);
        if (!line.empty()) {
            files.push_back(line);
        }
    }
    return files;
}

std::string GitManager::diff(const std::string& file) const {
    if (file.empty()) {
        return run_git("diff");
    }
    return run_git("diff -- \"" + file + "\"");
}

std::string GitManager::diff_staged(const std::string& file) const {
    if (file.empty()) {
        return run_git("diff --cached");
    }
    return run_git("diff --cached -- \"" + file + "\"");
}

bool GitManager::add(const std::string& path) {
    return run_git_bool("add \"" + path + "\"");
}

bool GitManager::add_all() {
    return run_git_bool("add -A");
}

bool GitManager::commit(const std::string& message) {
    std::string escaped_message = message;
    std::replace(escaped_message.begin(), escaped_message.end(), '"', '\'');
    return run_git_bool("commit -m \"" + escaped_message + "\"");
}

bool GitManager::push(const std::string& remote, const std::string& branch) {
    std::string target_branch = branch.empty() ? current_branch() : branch;
    return run_git_bool("push " + remote + " " + target_branch);
}

bool GitManager::pull(const std::string& remote, const std::string& branch) {
    std::string target_branch = branch.empty() ? current_branch() : branch;
    return run_git_bool("pull " + remote + " " + target_branch);
}

bool GitManager::checkout(const std::string& branch) {
    return run_git_bool("checkout " + branch);
}

bool GitManager::create_branch(const std::string& branch) {
    return run_git_bool("checkout -b " + branch);
}

std::vector<CommitInfo> GitManager::log(int count) const {
    std::vector<CommitInfo> commits;
    std::string format = "--format=%H|%an|%ad|%s";
    std::string result = run_git("log -" + std::to_string(count) + " " + format + " --date=short");
    std::istringstream iss(result);
    std::string line;
    while (std::getline(iss, line)) {
        auto parts = utils::split(line, '|');
        if (parts.size() >= 4) {
            CommitInfo ci;
            ci.hash = parts[0];
            ci.author = parts[1];
            ci.date = parts[2];
            ci.message = parts[3];
            commits.push_back(ci);
        }
    }
    return commits;
}

std::optional<std::string> GitManager::get_remote_url(const std::string& remote) const {
    std::string result = run_git("remote get-url " + remote);
    result = utils::trim(result);
    if (result.empty() || result.find("fatal:") != std::string::npos) {
        return std::nullopt;
    }
    return result;
}

std::string GitManager::show_file(const std::string& revision, const std::string& path) const {
    return run_git("show " + revision + ":" + path);
}

bool GitManager::stash() {
    return run_git_bool("stash");
}

bool GitManager::stash_pop() {
    return run_git_bool("stash pop");
}

}
