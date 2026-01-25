#include "profile_analyzer.hpp"
#include <sstream>
#include <regex>

namespace songbird {
namespace osint {

ProfileAnalyzer::ProfileAnalyzer(std::shared_ptr<ollama::OllamaClient> ollama_client)
    : ollama_(std::move(ollama_client)) {}

void ProfileAnalyzer::set_model(const std::string& model) {
    model_ = model;
}

void ProfileAnalyzer::set_progress_callback(ProgressCallback callback) {
    progress_callback_ = std::move(callback);
}

bool ProfileAnalyzer::is_available() const {
    return ollama_ && ollama_->is_available();
}

std::string ProfileAnalyzer::call_llm(const std::string& prompt, const std::string& system_prompt) {
    if (!is_available()) {
        return "[LLM unavailable]";
    }

    try {
        std::string sys = system_prompt.empty()
            ? "You are an OSINT analyst. Provide concise, factual analysis. No speculation. Be direct."
            : system_prompt;

        return ollama_->generate(model_, prompt, sys);
    } catch (const std::exception& e) {
        return std::string("[Error: ") + e.what() + "]";
    }
}

std::string ProfileAnalyzer::build_profile_prompt(const PlatformProfile& profile) {
    std::ostringstream ss;
    ss << "Analyze this social media profile:\n\n";
    ss << "Platform: " << platform_to_string(profile.platform) << "\n";
    ss << "Username: " << profile.username << "\n";

    if (!profile.display_name.empty())
        ss << "Name: " << profile.display_name << "\n";
    if (!profile.bio.empty())
        ss << "Bio: " << profile.bio << "\n";
    if (!profile.location.empty())
        ss << "Location: " << profile.location << "\n";
    if (!profile.website.empty())
        ss << "Website: " << profile.website << "\n";

    ss << "Followers: " << profile.followers << "\n";
    ss << "Following: " << profile.following << "\n";
    ss << "Posts: " << profile.posts_count << "\n";

    if (!profile.extra_data.empty()) {
        ss << "\nAdditional data:\n";
        for (const auto& [key, value] : profile.extra_data) {
            ss << "- " << key << ": " << value << "\n";
        }
    }

    if (!profile.recent_posts.empty()) {
        ss << "\nRecent activity:\n";
        for (size_t i = 0; i < std::min(profile.recent_posts.size(), size_t(3)); ++i) {
            ss << "- " << profile.recent_posts[i].content.substr(0, 200) << "\n";
        }
    }

    ss << "\nProvide a brief (2-3 sentences) summary of this profile.";
    return ss.str();
}

std::string ProfileAnalyzer::build_person_prompt(const Person& person) {
    std::ostringstream ss;
    ss << "Create a consolidated summary of this person based on their online presence:\n\n";

    ss << "Search query: " << person.search_query << "\n";

    if (!person.primary_name.empty())
        ss << "Primary name: " << person.primary_name << "\n";
    if (!person.primary_username.empty())
        ss << "Primary username: " << person.primary_username << "\n";

    if (!person.known_locations.empty()) {
        ss << "Known locations: ";
        for (const auto& loc : person.known_locations) {
            ss << loc << "; ";
        }
        ss << "\n";
    }

    ss << "\nProfiles found (" << person.successful_profiles() << "):\n";
    for (const auto& profile : person.profiles) {
        if (profile.status != ScrapeStatus::SUCCESS) continue;

        ss << "\n[" << platform_to_string(profile.platform) << "]\n";
        if (!profile.display_name.empty())
            ss << "Name: " << profile.display_name << "\n";
        if (!profile.bio.empty())
            ss << "Bio: " << profile.bio << "\n";
        if (!profile.location.empty())
            ss << "Location: " << profile.location << "\n";
        ss << "Followers: " << profile.followers << "\n";
    }

    ss << "\nProvide a comprehensive but concise summary (3-5 sentences) of this person's online identity.";
    return ss.str();
}

std::string ProfileAnalyzer::build_interests_prompt(const Person& person) {
    std::ostringstream ss;
    ss << "Based on the following social media profiles, list this person's likely interests and hobbies.\n\n";

    for (const auto& profile : person.profiles) {
        if (profile.status != ScrapeStatus::SUCCESS) continue;

        ss << "[" << platform_to_string(profile.platform) << "]\n";
        if (!profile.bio.empty())
            ss << "Bio: " << profile.bio << "\n";

        for (const auto& post : profile.recent_posts) {
            if (!post.content.empty()) {
                ss << "Post: " << post.content.substr(0, 300) << "\n";
            }
        }
        ss << "\n";
    }

    ss << "List 5-10 interests/hobbies as a simple list, one per line. Just the interest name, no explanation.";
    return ss.str();
}

std::string ProfileAnalyzer::build_personality_prompt(const Person& person) {
    std::ostringstream ss;
    ss << "Analyze the personality traits of this person based on their online presence.\n\n";

    for (const auto& profile : person.profiles) {
        if (profile.status != ScrapeStatus::SUCCESS) continue;

        ss << "[" << platform_to_string(profile.platform) << "]\n";
        if (!profile.bio.empty())
            ss << "Bio: " << profile.bio << "\n";

        for (const auto& post : profile.recent_posts) {
            if (!post.content.empty()) {
                ss << "Post: " << post.content.substr(0, 300) << "\n";
            }
        }
        ss << "\n";
    }

    ss << "List 3-5 personality traits that can be inferred. One trait per line, just the trait name.";
    return ss.str();
}

std::string ProfileAnalyzer::build_cross_platform_prompt(const Person& person) {
    std::ostringstream ss;
    ss << "Analyze the cross-platform presence of this person:\n\n";

    ss << "Known usernames: ";
    for (const auto& u : person.known_usernames) ss << u << ", ";
    ss << "\n";

    ss << "Known names: ";
    for (const auto& n : person.known_names) ss << n << ", ";
    ss << "\n";

    ss << "\nProfiles:\n";
    for (const auto& profile : person.profiles) {
        if (profile.status != ScrapeStatus::SUCCESS) continue;
        ss << "- " << platform_to_string(profile.platform) << ": @" << profile.username;
        if (!profile.display_name.empty()) ss << " (" << profile.display_name << ")";
        ss << "\n";

        for (const auto& link : profile.linked_accounts) {
            ss << "  -> linked: " << platform_to_string(link.platform) << " @" << link.username << "\n";
        }
    }

    ss << "\nAnalyze:\n";
    ss << "1. Are these profiles likely the same person? Why?\n";
    ss << "2. Any inconsistencies between profiles?\n";
    ss << "3. Confidence level (high/medium/low) that these are the same person.\n";
    ss << "\nBe concise, 3-5 sentences total.";
    return ss.str();
}

std::string ProfileAnalyzer::summarize_profile(const PlatformProfile& profile) {
    if (progress_callback_) {
        progress_callback_("Analyzing " + platform_to_string(profile.platform) + " profile...");
    }
    return call_llm(build_profile_prompt(profile));
}

std::string ProfileAnalyzer::summarize_person(const Person& person) {
    if (progress_callback_) {
        progress_callback_("Creating person summary...");
    }
    return call_llm(build_person_prompt(person));
}

std::vector<std::string> ProfileAnalyzer::parse_list_response(const std::string& response) {
    std::vector<std::string> items;
    std::istringstream stream(response);
    std::string line;

    while (std::getline(stream, line)) {
        std::regex prefix_regex("^[\\s\\-\\*\\d\\.\\)]+");
        line = std::regex_replace(line, prefix_regex, "");

        size_t start = line.find_first_not_of(" \t");
        if (start != std::string::npos) {
            size_t end = line.find_last_not_of(" \t\n\r");
            std::string item = line.substr(start, end - start + 1);
            if (!item.empty() && item.length() < 100) {
                items.push_back(item);
            }
        }
    }

    return items;
}

std::vector<std::string> ProfileAnalyzer::extract_interests(const Person& person) {
    if (progress_callback_) {
        progress_callback_("Extracting interests...");
    }
    std::string response = call_llm(build_interests_prompt(person));
    return parse_list_response(response);
}

std::vector<std::string> ProfileAnalyzer::extract_personality_traits(const Person& person) {
    if (progress_callback_) {
        progress_callback_("Analyzing personality traits...");
    }
    std::string response = call_llm(build_personality_prompt(person));
    return parse_list_response(response);
}

std::string ProfileAnalyzer::analyze_cross_platform(const Person& person) {
    if (progress_callback_) {
        progress_callback_("Analyzing cross-platform connections...");
    }
    return call_llm(build_cross_platform_prompt(person));
}

void ProfileAnalyzer::analyze_person(Person& person) {
    if (!is_available()) {
        person.llm_summary = "[LLM analysis unavailable - Ollama not running]";
        return;
    }

    if (person.successful_profiles() == 0) {
        person.llm_summary = "[No profiles found to analyze]";
        return;
    }

    person.llm_summary = summarize_person(person);
    person.interests = extract_interests(person);
    person.personality_traits = extract_personality_traits(person);

    if (person.successful_profiles() > 1) {
        std::string cross_analysis = analyze_cross_platform(person);
        person.llm_summary += "\n\n[Cross-Platform Analysis]\n" + cross_analysis;
    }
}

}
}
