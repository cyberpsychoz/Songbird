#pragma once

#include <string>
#include <map>
#include <vector>
#include <functional>
#include <optional>
#include <chrono>
#include <random>

namespace songbird {
namespace osint {

struct HttpResponse {
    int status_code = 0;
    std::string body;
    std::map<std::string, std::string> headers;
    std::string error;
    double elapsed_seconds = 0.0;
    bool success = false;
};

struct HttpRequest {
    std::string url;
    std::string method = "GET";
    std::map<std::string, std::string> headers;
    std::string body;
    int timeout_seconds = 30;
    bool follow_redirects = true;
    int max_redirects = 5;
};

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    HttpResponse get(const std::string& url);
    HttpResponse get(const HttpRequest& request);
    HttpResponse post(const std::string& url, const std::string& body,
                      const std::string& content_type = "application/json");

    void set_proxy(const std::string& proxy_url);
    void set_timeout(int seconds);
    void set_delay_range(int min_ms, int max_ms);
    void enable_anti_detection(bool enable);
    void set_custom_user_agent(const std::string& ua);

    std::string get_random_user_agent() const;
    void apply_random_delay();

    static std::string url_encode(const std::string& str);
    static std::string extract_domain(const std::string& url);

private:
    void init_curl();
    void cleanup_curl();
    HttpResponse perform_request(const HttpRequest& request);
    std::map<std::string, std::string> get_browser_headers() const;

    void* curl_handle_ = nullptr;
    std::string proxy_url_;
    int timeout_seconds_ = 30;
    int delay_min_ms_ = 500;
    int delay_max_ms_ = 2000;
    bool anti_detection_ = true;
    std::string custom_user_agent_;

    mutable std::mt19937 rng_;
    static const std::vector<std::string> USER_AGENTS;
    static const std::vector<std::string> ACCEPT_LANGUAGES;
};

}
}
