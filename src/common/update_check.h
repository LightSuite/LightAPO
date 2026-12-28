#pragma once

#include <string>

// Small pure helpers for the GitHub release update check.
// Kept free of Win32/UI dependencies so they can be unit tested.

struct AppVersion {
    int major = 0;
    int minor = 0;
    int patch = 0;
};

bool parse_app_version(const char* text, AppVersion* out);
bool version_is_newer(const char* candidate, const AppVersion& current);

// Extract a JSON string value for "key" from a flat GitHub API response body.
bool extract_json_string_value(const std::string& body, const char* key, std::string* out);

// Parse the fields used from /repos/.../releases/latest.
// Returns the normalized version (without leading v) and the release page URL.
bool parse_latest_release(const std::string& body, std::string* version, std::string* url);

struct ReleaseInfo {
    std::string version;
    std::string url;
    std::string setup_url;
    std::string sha256_url;

    bool downloadable() const
    {
        return !version.empty() && !setup_url.empty() && !sha256_url.empty();
    }
};

// Full release parse: version, release page URL and validated Setup.exe +
// Setup.exe.sha256 asset URLs (only from the canonical LightAPO release path).
bool parse_latest_release_info(const std::string& body, ReleaseInfo* out);

// Exact-URL validation for a release asset (version must be X.Y.Z and the URL
// must be https://github.com/LightSuite/LightAPO/releases/download/v<ver>/<asset>).
bool is_allowed_release_asset_url(const std::string& url, const std::string& version,
                                  const char* asset_name);

// Parse a SHA-256 sidecar ("<64 hex>  filename"); outputs lowercase hex.
bool parse_sha256_sidecar(const std::string& text, std::string* hex_lower);
