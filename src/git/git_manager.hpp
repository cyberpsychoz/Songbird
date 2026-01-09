#pragma once

#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace songbird::git {

struct FileStatus {
    std::string path;
    char index_status;
    char worktree_status;
};

struct CommitInfo {
    std::string hash;
    std::string author;
    std::string date;
    std::string message;
};

class GitManager {
public:
    explicit GitManager(const std::filesystem::path& repo_path);

    bool is_git_repo() const;
    std::string current_branch() const;
    std::vector<std::string> list_branches() const;
    std::vector<FileStatus> status() const;
    std::vector<std::string> changed_files() const;
    std::vector<std::string> staged_files() const;
    std::string diff(const std::string& file = "") const;
    std::string diff_staged(const std::string& file = "") const;

    bool add(const std::string& path);
    bool add_all();
    bool commit(const std::string& message);
    bool push(const std::string& remote = "origin", const std::string& branch = "");
    bool pull(const std::string& remote = "origin", const std::string& branch = "");
    bool checkout(const std::string& branch);
    bool create_branch(const std::string& branch);

    std::vector<CommitInfo> log(int count = 10) const;
    std::optional<std::string> get_remote_url(const std::string& remote = "origin") const;
    std::string show_file(const std::string& revision, const std::string& path) const;

    bool stash();
    bool stash_pop();

private:
    std::filesystem::path repo_path_;

    std::string run_git(const std::string& args) const;
    bool run_git_bool(const std::string& args) const;
};

}
