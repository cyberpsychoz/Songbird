#pragma once

#include "../data_models.hpp"
#include "../../ollama/ollama_client.hpp"
#include <memory>
#include <functional>

namespace songbird {
namespace osint {

using ProgressCallback = std::function<void(const std::string&)>;

class ProfileAnalyzer {
public:
    ProfileAnalyzer(std::shared_ptr<ollama::OllamaClient> ollama_client);

    void set_model(const std::string& model);
    void set_progress_callback(ProgressCallback callback);

    std::string summarize_profile(const PlatformProfile& profile);
    std::string summarize_person(const Person& person);

    std::vector<std::string> extract_interests(const Person& person);
    std::vector<std::string> extract_personality_traits(const Person& person);

    std::string analyze_cross_platform(const Person& person);

    void analyze_person(Person& person);

    bool is_available() const;

private:
    std::shared_ptr<ollama::OllamaClient> ollama_;
    std::string model_ = "llama3.2";
    ProgressCallback progress_callback_;

    std::string build_profile_prompt(const PlatformProfile& profile);
    std::string build_person_prompt(const Person& person);
    std::string build_interests_prompt(const Person& person);
    std::string build_personality_prompt(const Person& person);
    std::string build_cross_platform_prompt(const Person& person);

    std::string call_llm(const std::string& prompt, const std::string& system_prompt = "");
    std::vector<std::string> parse_list_response(const std::string& response);
};

}
}
