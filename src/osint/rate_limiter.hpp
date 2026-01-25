#pragma once

#include "data_models.hpp"
#include <map>
#include <chrono>
#include <mutex>
#include <deque>

namespace songbird {
namespace osint {

struct RateLimitConfig {
    int requests_per_window = 60;
    int window_seconds = 60;
    int min_delay_ms = 500;
    int max_delay_ms = 2000;
    int cooldown_seconds = 300;
};

class RateLimiter {
public:
    RateLimiter();

    void configure_platform(Platform platform, const RateLimitConfig& config);
    bool can_request(Platform platform);
    void record_request(Platform platform);
    void record_rate_limit(Platform platform);
    int get_wait_time_ms(Platform platform);
    void reset(Platform platform);
    void reset_all();

    RateLimitConfig get_config(Platform platform) const;
    int get_remaining_requests(Platform platform) const;
    bool is_in_cooldown(Platform platform) const;

private:
    struct PlatformState {
        RateLimitConfig config;
        std::deque<std::chrono::steady_clock::time_point> request_times;
        std::chrono::steady_clock::time_point cooldown_until;
        bool in_cooldown = false;
    };

    void cleanup_old_requests(PlatformState& state);
    RateLimitConfig get_default_config(Platform platform) const;

    std::map<Platform, PlatformState> states_;
    mutable std::mutex mutex_;
};

}
}
