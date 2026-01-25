#include "rate_limiter.hpp"
#include <thread>
#include <algorithm>

namespace songbird {
namespace osint {

RateLimiter::RateLimiter() {
    for (int i = 0; i <= static_cast<int>(Platform::UNKNOWN); ++i) {
        Platform p = static_cast<Platform>(i);
        states_[p].config = get_default_config(p);
    }
}

RateLimitConfig RateLimiter::get_default_config(Platform platform) const {
    RateLimitConfig config;

    switch (platform) {
        case Platform::GITHUB:
            config.requests_per_window = 60;
            config.window_seconds = 3600;
            config.min_delay_ms = 1000;
            config.max_delay_ms = 2000;
            break;

        case Platform::REDDIT:
            config.requests_per_window = 30;
            config.window_seconds = 60;
            config.min_delay_ms = 2000;
            config.max_delay_ms = 4000;
            break;

        case Platform::TWITTER:
            config.requests_per_window = 20;
            config.window_seconds = 60;
            config.min_delay_ms = 3000;
            config.max_delay_ms = 6000;
            break;

        case Platform::VK:
            config.requests_per_window = 30;
            config.window_seconds = 60;
            config.min_delay_ms = 2000;
            config.max_delay_ms = 4000;
            break;

        case Platform::TELEGRAM:
            config.requests_per_window = 20;
            config.window_seconds = 60;
            config.min_delay_ms = 3000;
            config.max_delay_ms = 5000;
            break;

        case Platform::INSTAGRAM:
            config.requests_per_window = 10;
            config.window_seconds = 60;
            config.min_delay_ms = 5000;
            config.max_delay_ms = 10000;
            break;

        case Platform::LINKEDIN:
            config.requests_per_window = 10;
            config.window_seconds = 60;
            config.min_delay_ms = 5000;
            config.max_delay_ms = 10000;
            break;

        case Platform::STACKOVERFLOW:
            config.requests_per_window = 30;
            config.window_seconds = 60;
            config.min_delay_ms = 1000;
            config.max_delay_ms = 2000;
            break;

        case Platform::GITLAB:
            config.requests_per_window = 60;
            config.window_seconds = 60;
            config.min_delay_ms = 1000;
            config.max_delay_ms = 2000;
            break;

        case Platform::HACKERNEWS:
            config.requests_per_window = 30;
            config.window_seconds = 60;
            config.min_delay_ms = 1000;
            config.max_delay_ms = 2000;
            break;

        case Platform::DEVTO:
            config.requests_per_window = 30;
            config.window_seconds = 60;
            config.min_delay_ms = 1000;
            config.max_delay_ms = 2000;
            break;

        default:
            config.requests_per_window = 20;
            config.window_seconds = 60;
            config.min_delay_ms = 2000;
            config.max_delay_ms = 5000;
            break;
    }

    return config;
}

void RateLimiter::configure_platform(Platform platform, const RateLimitConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    states_[platform].config = config;
}

void RateLimiter::cleanup_old_requests(PlatformState& state) {
    auto now = std::chrono::steady_clock::now();
    auto window = std::chrono::seconds(state.config.window_seconds);

    while (!state.request_times.empty()) {
        if (now - state.request_times.front() > window) {
            state.request_times.pop_front();
        } else {
            break;
        }
    }
}

bool RateLimiter::can_request(Platform platform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& state = states_[platform];
    auto now = std::chrono::steady_clock::now();

    if (state.in_cooldown) {
        if (now >= state.cooldown_until) {
            state.in_cooldown = false;
        } else {
            return false;
        }
    }

    cleanup_old_requests(state);
    return static_cast<int>(state.request_times.size()) < state.config.requests_per_window;
}

void RateLimiter::record_request(Platform platform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& state = states_[platform];
    state.request_times.push_back(std::chrono::steady_clock::now());
}

void RateLimiter::record_rate_limit(Platform platform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& state = states_[platform];
    state.in_cooldown = true;
    state.cooldown_until = std::chrono::steady_clock::now() +
                           std::chrono::seconds(state.config.cooldown_seconds);
}

int RateLimiter::get_wait_time_ms(Platform platform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& state = states_[platform];
    auto now = std::chrono::steady_clock::now();

    if (state.in_cooldown) {
        if (now >= state.cooldown_until) {
            state.in_cooldown = false;
        } else {
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                state.cooldown_until - now);
            return static_cast<int>(remaining.count());
        }
    }

    cleanup_old_requests(state);

    if (static_cast<int>(state.request_times.size()) >= state.config.requests_per_window) {
        auto oldest = state.request_times.front();
        auto window = std::chrono::seconds(state.config.window_seconds);
        auto wait_until = oldest + window;
        auto wait_time = std::chrono::duration_cast<std::chrono::milliseconds>(wait_until - now);
        return std::max(0, static_cast<int>(wait_time.count()));
    }

    return 0;
}

void RateLimiter::reset(Platform platform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& state = states_[platform];
    state.request_times.clear();
    state.in_cooldown = false;
}

void RateLimiter::reset_all() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [platform, state] : states_) {
        state.request_times.clear();
        state.in_cooldown = false;
    }
}

RateLimitConfig RateLimiter::get_config(Platform platform) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = states_.find(platform);
    if (it != states_.end()) {
        return it->second.config;
    }
    return get_default_config(platform);
}

int RateLimiter::get_remaining_requests(Platform platform) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = states_.find(platform);
    if (it == states_.end()) {
        return get_default_config(platform).requests_per_window;
    }

    const auto& state = it->second;
    int used = static_cast<int>(state.request_times.size());
    return std::max(0, state.config.requests_per_window - used);
}

bool RateLimiter::is_in_cooldown(Platform platform) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = states_.find(platform);
    if (it == states_.end()) {
        return false;
    }

    const auto& state = it->second;
    if (!state.in_cooldown) {
        return false;
    }

    return std::chrono::steady_clock::now() < state.cooldown_until;
}

}
}
