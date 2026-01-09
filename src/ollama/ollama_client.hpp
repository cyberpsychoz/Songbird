#pragma once

#include <string>
#include <vector>
#include <functional>
#include <nlohmann/json.hpp>

namespace songbird::ollama {

struct Message {
    std::string role;
    std::string content;

    nlohmann::json to_json() const;
    static Message from_json(const nlohmann::json& j);
};

struct Model {
    std::string name;
    std::string modified_at;
    size_t size;
};

class OllamaClient {
public:
    explicit OllamaClient(const std::string& base_url = "http://localhost:11434");

    std::vector<Model> list_models();
    std::string generate(const std::string& model, const std::string& prompt,
                         const std::string& system_prompt = "");
    std::string chat(const std::string& model, std::vector<Message>& messages,
                     const std::string& system_prompt = "");
    bool is_available();

    using StreamCallback = std::function<void(const std::string&)>;
    std::string generate_stream(const std::string& model, const std::string& prompt,
                                 StreamCallback callback, const std::string& system_prompt = "");
    std::string chat_stream(const std::string& model, std::vector<Message>& messages,
                            StreamCallback callback, const std::string& system_prompt = "");

private:
    std::string base_url_;

    std::string http_get(const std::string& endpoint);
    std::string http_post(const std::string& endpoint, const nlohmann::json& body);
    std::string http_post_stream(const std::string& endpoint, const nlohmann::json& body,
                                  StreamCallback callback);
};

}
