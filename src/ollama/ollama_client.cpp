#include "ollama_client.hpp"
#include <curl/curl.h>
#include <stdexcept>
#include <iostream>

namespace songbird::ollama {

nlohmann::json Message::to_json() const {
    return {{"role", role}, {"content", content}};
}

Message Message::from_json(const nlohmann::json& j) {
    return Message{j["role"].get<std::string>(), j["content"].get<std::string>()};
}

namespace {

struct WriteData {
    std::string* response;
    OllamaClient::StreamCallback* callback;
};

size_t write_callback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    size_t total = size * nmemb;
    auto* data = static_cast<WriteData*>(userdata);
    std::string chunk(ptr, total);

    if (data->callback && *data->callback) {
        try {
            size_t pos = 0;
            while ((pos = chunk.find('\n')) != std::string::npos) {
                std::string line = chunk.substr(0, pos);
                chunk.erase(0, pos + 1);
                if (!line.empty()) {
                    auto json_response = nlohmann::json::parse(line);
                    if (json_response.contains("response")) {
                        (*data->callback)(json_response["response"].get<std::string>());
                    } else if (json_response.contains("message")) {
                        (*data->callback)(json_response["message"]["content"].get<std::string>());
                    }
                }
            }
        } catch (...) {}
    }

    data->response->append(ptr, total);
    return total;
}

size_t simple_write_callback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* response = static_cast<std::string*>(userdata);
    response->append(ptr, size * nmemb);
    return size * nmemb;
}

}

OllamaClient::OllamaClient(const std::string& base_url) : base_url_(base_url) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

std::vector<Model> OllamaClient::list_models() {
    std::vector<Model> models;
    try {
        std::string response = http_get("/api/tags");
        auto json = nlohmann::json::parse(response);
        for (const auto& m : json["models"]) {
            models.push_back({
                m["name"].get<std::string>(),
                m.value("modified_at", ""),
                m.value("size", size_t(0))
            });
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to list models: " << e.what() << std::endl;
    }
    return models;
}

std::string OllamaClient::generate(const std::string& model, const std::string& prompt,
                                    const std::string& system_prompt) {
    nlohmann::json body = {
        {"model", model},
        {"prompt", prompt},
        {"stream", false}
    };
    if (!system_prompt.empty()) {
        body["system"] = system_prompt;
    }

    try {
        std::string response = http_post("/api/generate", body);
        auto json = nlohmann::json::parse(response);
        return json.value("response", "");
    } catch (const std::exception& e) {
        return "Error: " + std::string(e.what());
    }
}

std::string OllamaClient::chat(const std::string& model, std::vector<Message>& messages,
                                const std::string& system_prompt) {
    nlohmann::json json_messages = nlohmann::json::array();

    if (!system_prompt.empty()) {
        json_messages.push_back({{"role", "system"}, {"content", system_prompt}});
    }

    for (const auto& msg : messages) {
        json_messages.push_back(msg.to_json());
    }

    nlohmann::json body = {
        {"model", model},
        {"messages", json_messages},
        {"stream", false}
    };

    try {
        std::string response = http_post("/api/chat", body);
        auto json = nlohmann::json::parse(response);
        std::string content;
        if (json.contains("message") && json["message"].contains("content") &&
            !json["message"]["content"].is_null()) {
            content = json["message"]["content"].get<std::string>();
        } else if (json.contains("error")) {
            content = "API Error: " + json.value("error", "Unknown error");
        } else {
            content = "Empty response from model";
        }
        messages.push_back({"assistant", content});
        return content;
    } catch (const std::exception& e) {
        return "Error: " + std::string(e.what());
    }
}

std::string OllamaClient::generate_stream(const std::string& model, const std::string& prompt,
                                           StreamCallback callback, const std::string& system_prompt) {
    nlohmann::json body = {
        {"model", model},
        {"prompt", prompt},
        {"stream", true}
    };
    if (!system_prompt.empty()) {
        body["system"] = system_prompt;
    }
    return http_post_stream("/api/generate", body, callback);
}

std::string OllamaClient::chat_stream(const std::string& model, std::vector<Message>& messages,
                                       StreamCallback callback, const std::string& system_prompt) {
    nlohmann::json json_messages = nlohmann::json::array();

    if (!system_prompt.empty()) {
        json_messages.push_back({{"role", "system"}, {"content", system_prompt}});
    }

    for (const auto& msg : messages) {
        json_messages.push_back(msg.to_json());
    }

    nlohmann::json body = {
        {"model", model},
        {"messages", json_messages},
        {"stream", true}
    };

    std::string full_response;
    auto capturing_callback = [&full_response, &callback](const std::string& chunk) {
        full_response += chunk;
        if (callback) callback(chunk);
    };

    http_post_stream("/api/chat", body, capturing_callback);
    messages.push_back({"assistant", full_response});
    return full_response;
}

bool OllamaClient::is_available() {
    try {
        http_get("/api/tags");
        return true;
    } catch (...) {
        return false;
    }
}

std::string OllamaClient::http_get(const std::string& endpoint) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("Failed to initialize CURL");
    }

    std::string response;
    std::string url = base_url_ + endpoint;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, simple_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(res));
    }
    return response;
}

std::string OllamaClient::http_post(const std::string& endpoint, const nlohmann::json& body) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("Failed to initialize CURL");
    }

    std::string response;
    std::string url = base_url_ + endpoint;
    std::string body_str = body.dump();

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_str.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, simple_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(res));
    }
    return response;
}

std::string OllamaClient::http_post_stream(const std::string& endpoint, const nlohmann::json& body,
                                            StreamCallback callback) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("Failed to initialize CURL");
    }

    std::string response;
    WriteData data{&response, &callback};
    std::string url = base_url_ + endpoint;
    std::string body_str = body.dump();

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_str.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &data);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 600L);

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(res));
    }
    return response;
}

}
