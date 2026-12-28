#include "update_check.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static const char* kReleaseApiPrefix = "https://github.com/LightSuite/LightAPO/releases/";
static const char* kReleaseDownloadPrefix = "https://github.com/LightSuite/LightAPO/releases/download/v";

bool parse_app_version(const char* text, AppVersion* out)
{
    if (!text || !out)
        return false;
    while (*text == ' ' || *text == 'v' || *text == 'V')
        text++;
    char* end = nullptr;
    long major = strtol(text, &end, 10);
    if (end == text || *end != '.')
        return false;
    text = end + 1;
    long minor = strtol(text, &end, 10);
    if (end == text || *end != '.')
        return false;
    text = end + 1;
    long patch = strtol(text, &end, 10);
    if (end == text)
        return false;
    if (major < 0 || minor < 0 || patch < 0)
        return false;
    out->major = (int)major;
    out->minor = (int)minor;
    out->patch = (int)patch;
    return true;
}

bool version_is_newer(const char* candidate, const AppVersion& current)
{
    AppVersion latest;
    if (!parse_app_version(candidate, &latest))
        return false;
    if (latest.major != current.major)
        return latest.major > current.major;
    if (latest.minor != current.minor)
        return latest.minor > current.minor;
    return latest.patch > current.patch;
}

static bool parse_json_string_from(const std::string& body, size_t key_pos, const char* key,
                                   size_t* next_pos, std::string* out)
{
    std::string pattern = std::string("\"") + key + "\"";
    size_t pos = body.find(pattern, key_pos);
    if (pos == std::string::npos)
        return false;
    pos = body.find(':', pos + pattern.size());
    if (pos == std::string::npos)
        return false;
    pos++;
    while (pos < body.size() &&
           (body[pos] == ' ' || body[pos] == '\t' || body[pos] == '\r' || body[pos] == '\n'))
        pos++;
    if (pos >= body.size() || body[pos] != '"')
        return false;
    pos++;
    std::string result;
    while (pos < body.size()) {
        char c = body[pos++];
        if (c == '"') {
            *out = result;
            if (next_pos)
                *next_pos = pos;
            return true;
        }
        if (c == '\\' && pos < body.size()) {
            char esc = body[pos++];
            if (esc == 'n') result.push_back('\n');
            else if (esc == 'r') result.push_back('\r');
            else if (esc == 't') result.push_back('\t');
            else if (esc == 'u') {
                if (pos + 4 <= body.size())
                    pos += 4;
            } else {
                result.push_back(esc);
            }
        } else {
            result.push_back(c);
        }
    }
    return false;
}

bool extract_json_string_value(const std::string& body, const char* key, std::string* out)
{
    if (!key || !out)
        return false;
    return parse_json_string_from(body, 0, key, nullptr, out);
}

static void extract_all_json_string_values(const std::string& body, const char* key,
                                           std::vector<std::string>& out)
{
    out.clear();
    size_t pos = 0;
    for (;;) {
        std::string value;
        size_t next = 0;
        if (!parse_json_string_from(body, pos, key, &next, &value))
            break;
        out.push_back(value);
        pos = next;
    }
}

bool is_allowed_release_asset_url(const std::string& url, const std::string& version,
                                  const char* asset_name)
{
    if (!asset_name || !asset_name[0] || version.empty())
        return false;
    if (strstr(asset_name, "..") || strstr(asset_name, "/") || strstr(asset_name, "\\"))
        return false;
    AppVersion parsed;
    if (!parse_app_version(version.c_str(), &parsed))
        return false;
    // Version must already be canonical digits-and-dots so it cannot alter the path.
    char canonical[48];
    snprintf(canonical, sizeof(canonical), "%d.%d.%d", parsed.major, parsed.minor, parsed.patch);
    if (version != canonical)
        return false;
    std::string expected = std::string(kReleaseDownloadPrefix) + version + "/" + asset_name;
    return url == expected;
}

bool parse_latest_release_info(const std::string& body, ReleaseInfo* out)
{
    if (!out)
        return false;
    ReleaseInfo info;
    std::string tag, release_url;
    if (!extract_json_string_value(body, "tag_name", &tag))
        return false;
    if (!extract_json_string_value(body, "html_url", &release_url))
        return false;
    if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V'))
        tag.erase(0, 1);
    AppVersion parsed;
    if (!parse_app_version(tag.c_str(), &parsed))
        return false;
    if (release_url.rfind(kReleaseApiPrefix, 0) != 0)
        return false;
    info.version = tag;
    info.url = release_url;

    const std::string setup_expected =
        std::string(kReleaseDownloadPrefix) + tag + "/LightAPO-Setup.exe";
    const std::string sha_expected = setup_expected + ".sha256";
    std::vector<std::string> urls;
    extract_all_json_string_values(body, "browser_download_url", urls);
    for (const std::string& candidate : urls) {
        if (candidate == setup_expected &&
            is_allowed_release_asset_url(candidate, tag, "LightAPO-Setup.exe"))
            info.setup_url = candidate;
        else if (candidate == sha_expected &&
                 is_allowed_release_asset_url(candidate, tag, "LightAPO-Setup.exe.sha256"))
            info.sha256_url = candidate;
    }
    *out = info;
    return true;
}

bool parse_latest_release(const std::string& body, std::string* version, std::string* url)
{
    if (!version || !url)
        return false;
    ReleaseInfo info;
    if (!parse_latest_release_info(body, &info))
        return false;
    *version = info.version;
    *url = info.url;
    return true;
}

bool parse_sha256_sidecar(const std::string& text, std::string* hex_lower)
{
    if (!hex_lower)
        return false;
    hex_lower->clear();
    size_t i = 0;
    // Optional UTF-8 BOM.
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF &&
        (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
        i = 3;
    while (i < text.size() &&
           (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n'))
        ++i;
    std::string out;
    while (i < text.size() && out.size() < 64) {
        unsigned char c = (unsigned char)text[i];
        if (!std::isxdigit(c))
            return false;
        out.push_back((char)std::tolower(c));
        ++i;
    }
    if (out.size() != 64)
        return false;
    if (i < text.size() && !std::isspace((unsigned char)text[i]) && text[i] != '*' &&
        text[i] != ' ')
        return false;
    *hex_lower = out;
    return true;
}
