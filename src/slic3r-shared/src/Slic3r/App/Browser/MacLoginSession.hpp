#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace Slic3r::App::Browser {

// The Prusa account client exchanges an alphanumeric code. Hand it only the
// canonical login URL, never another app action or an ambiguous query.
inline std::string mac_login_callback(std::string_view url)
{
    const auto query = url.find('?');
    if (query == url.npos || url.find('#') != url.npos)
        return {};
    const auto endpoint = url.substr(0, query);
    if (endpoint != "prusaslicer://login" && endpoint != "prusaslicer://login/")
        return {};
    url.remove_prefix(query + 1);
    std::string_view code;
    while (!url.empty()) {
        const auto end = url.find('&');
        const auto field = url.substr(0, end);
        if (field.starts_with("error="))
            return {};
        if (field.starts_with("code=")) {
            if (!code.empty())
                return {};
            code = field.substr(5);
            if (code.empty() || code.find_first_not_of(
                    "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") != code.npos)
                return {};
        }
        if (end == url.npos)
            break;
        url.remove_prefix(end + 1);
    }
    return code.empty() ? std::string{} : "prusaslicer://login?code=" + std::string(code);
}

struct MacLoginSession;

// Releasing the handle cancels the browser and invalidates queued callbacks.
std::shared_ptr<MacLoginSession> start_mac_login(
    const std::string& url, std::function<void(std::string)> completion);

} // namespace Slic3r::App::Browser
