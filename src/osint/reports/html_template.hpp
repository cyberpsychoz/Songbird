#pragma once

#include <string>

namespace songbird {
namespace osint {

const std::string HTML_TEMPLATE = R"(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>OSINT Report: {{QUERY}}</title>
    <style>
        :root {
            --bg-primary: #0d1117;
            --bg-secondary: #161b22;
            --bg-tertiary: #21262d;
            --text-primary: #c9d1d9;
            --text-secondary: #8b949e;
            --accent: #58a6ff;
            --accent-hover: #79b8ff;
            --success: #3fb950;
            --warning: #d29922;
            --danger: #f85149;
            --border: #30363d;
        }
        * {
            box-sizing: border-box;
            margin: 0;
            padding: 0;
        }
        body {
            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif;
            background: var(--bg-primary);
            color: var(--text-primary);
            line-height: 1.6;
            padding: 20px;
        }
        .container {
            max-width: 1200px;
            margin: 0 auto;
        }
        header {
            text-align: center;
            padding: 40px 0;
            border-bottom: 1px solid var(--border);
            margin-bottom: 30px;
        }
        header h1 {
            font-size: 2.5em;
            color: var(--accent);
            margin-bottom: 10px;
        }
        header .meta {
            color: var(--text-secondary);
            font-size: 0.9em;
        }
        .stats-grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
            gap: 20px;
            margin-bottom: 30px;
        }
        .stat-card {
            background: var(--bg-secondary);
            border: 1px solid var(--border);
            border-radius: 8px;
            padding: 20px;
            text-align: center;
        }
        .stat-card .value {
            font-size: 2em;
            font-weight: bold;
            color: var(--accent);
        }
        .stat-card .label {
            color: var(--text-secondary);
            font-size: 0.9em;
        }
        .section {
            background: var(--bg-secondary);
            border: 1px solid var(--border);
            border-radius: 8px;
            padding: 25px;
            margin-bottom: 25px;
        }
        .section h2 {
            color: var(--accent);
            margin-bottom: 20px;
            padding-bottom: 10px;
            border-bottom: 1px solid var(--border);
        }
        .profile-card {
            display: flex;
            gap: 20px;
            padding: 20px;
            background: var(--bg-tertiary);
            border-radius: 8px;
            margin-bottom: 15px;
        }
        .profile-avatar {
            width: 80px;
            height: 80px;
            border-radius: 50%;
            object-fit: cover;
            background: var(--bg-secondary);
        }
        .profile-info {
            flex: 1;
        }
        .profile-info h3 {
            color: var(--text-primary);
            margin-bottom: 5px;
        }
        .profile-info .username {
            color: var(--accent);
            font-size: 0.9em;
        }
        .profile-info .bio {
            color: var(--text-secondary);
            margin: 10px 0;
            font-size: 0.9em;
        }
        .profile-stats {
            display: flex;
            gap: 20px;
            margin-top: 10px;
            font-size: 0.85em;
        }
        .profile-stats span {
            color: var(--text-secondary);
        }
        .profile-stats strong {
            color: var(--text-primary);
        }
        .platform-badge {
            display: inline-block;
            padding: 4px 12px;
            border-radius: 20px;
            font-size: 0.8em;
            font-weight: 500;
            background: var(--bg-tertiary);
            color: var(--accent);
            border: 1px solid var(--accent);
        }
        .tag-list {
            display: flex;
            flex-wrap: wrap;
            gap: 10px;
        }
        .tag {
            padding: 6px 14px;
            background: var(--bg-tertiary);
            border-radius: 20px;
            font-size: 0.85em;
            color: var(--text-secondary);
        }
        .summary-text {
            color: var(--text-secondary);
            line-height: 1.8;
            white-space: pre-wrap;
        }
        .linked-accounts {
            margin-top: 10px;
        }
        .linked-account {
            display: inline-block;
            padding: 3px 10px;
            margin: 3px;
            background: var(--bg-secondary);
            border-radius: 4px;
            font-size: 0.8em;
            color: var(--accent);
            text-decoration: none;
        }
        .linked-account:hover {
            background: var(--bg-tertiary);
        }
        .post-card {
            background: var(--bg-tertiary);
            border-radius: 6px;
            padding: 15px;
            margin-bottom: 10px;
        }
        .post-content {
            color: var(--text-primary);
            font-size: 0.9em;
            margin-bottom: 10px;
        }
        .post-meta {
            display: flex;
            gap: 15px;
            font-size: 0.8em;
            color: var(--text-secondary);
        }
        .extra-data {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
            gap: 10px;
        }
        .extra-item {
            padding: 10px;
            background: var(--bg-tertiary);
            border-radius: 4px;
        }
        .extra-item .key {
            color: var(--text-secondary);
            font-size: 0.8em;
        }
        .extra-item .value {
            color: var(--text-primary);
        }
        footer {
            text-align: center;
            padding: 30px;
            color: var(--text-secondary);
            font-size: 0.85em;
            border-top: 1px solid var(--border);
            margin-top: 30px;
        }
        a {
            color: var(--accent);
            text-decoration: none;
        }
        a:hover {
            color: var(--accent-hover);
            text-decoration: underline;
        }
        .status-success { color: var(--success); }
        .status-error { color: var(--danger); }
        .status-warning { color: var(--warning); }
    </style>
</head>
<body>
    <div class="container">
        <header>
            <h1>OSINT Report</h1>
            <div class="meta">
                <p>Query: <strong>{{QUERY}}</strong> ({{SEARCH_TYPE}})</p>
                <p>Generated: {{TIMESTAMP}}</p>
            </div>
        </header>

        <div class="stats-grid">
            <div class="stat-card">
                <div class="value">{{PLATFORMS_SEARCHED}}</div>
                <div class="label">Platforms Searched</div>
            </div>
            <div class="stat-card">
                <div class="value">{{PROFILES_FOUND}}</div>
                <div class="label">Profiles Found</div>
            </div>
            <div class="stat-card">
                <div class="value">{{DURATION}}s</div>
                <div class="label">Search Duration</div>
            </div>
        </div>

        {{#HAS_SUMMARY}}
        <div class="section">
            <h2>AI Analysis</h2>
            <div class="summary-text">{{SUMMARY}}</div>
        </div>
        {{/HAS_SUMMARY}}

        {{#HAS_INTERESTS}}
        <div class="section">
            <h2>Detected Interests</h2>
            <div class="tag-list">
                {{INTERESTS}}
            </div>
        </div>
        {{/HAS_INTERESTS}}

        {{#HAS_TRAITS}}
        <div class="section">
            <h2>Personality Traits</h2>
            <div class="tag-list">
                {{TRAITS}}
            </div>
        </div>
        {{/HAS_TRAITS}}

        <div class="section">
            <h2>Profiles Found</h2>
            {{PROFILES}}
        </div>

        <footer>
            <p>Generated by Songbird OSINT Tool</p>
            <p>Report ID: {{REPORT_ID}}</p>
        </footer>
    </div>
</body>
</html>
)";

const std::string PROFILE_CARD_TEMPLATE = R"(
<div class="profile-card">
    <img class="profile-avatar" src="{{AVATAR}}" alt="Avatar" onerror="this.src='data:image/svg+xml,<svg xmlns=%22http://www.w3.org/2000/svg%22 viewBox=%220 0 100 100%22><rect fill=%22%2321262d%22 width=%22100%22 height=%22100%22/><text x=%2250%22 y=%2250%22 text-anchor=%22middle%22 dy=%22.3em%22 fill=%22%238b949e%22 font-size=%2240%22>?</text></svg>'">
    <div class="profile-info">
        <span class="platform-badge">{{PLATFORM}}</span>
        <h3>{{DISPLAY_NAME}}</h3>
        <div class="username">@{{USERNAME}}</div>
        {{#HAS_BIO}}<div class="bio">{{BIO}}</div>{{/HAS_BIO}}
        {{#HAS_LOCATION}}<div class="bio">Location: {{LOCATION}}</div>{{/HAS_LOCATION}}
        <div class="profile-stats">
            <span><strong>{{FOLLOWERS}}</strong> followers</span>
            <span><strong>{{FOLLOWING}}</strong> following</span>
            <span><strong>{{POSTS}}</strong> posts</span>
        </div>
        {{#HAS_LINKS}}
        <div class="linked-accounts">
            Linked: {{LINKED_ACCOUNTS}}
        </div>
        {{/HAS_LINKS}}
        {{#HAS_EXTRA}}
        <div class="extra-data">
            {{EXTRA_DATA}}
        </div>
        {{/HAS_EXTRA}}
        <p style="margin-top: 10px;"><a href="{{PROFILE_URL}}" target="_blank">View Profile</a></p>
    </div>
</div>
)";

}
}
