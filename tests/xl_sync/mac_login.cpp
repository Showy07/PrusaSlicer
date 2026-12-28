#include "Slic3r/App/Browser/MacLoginSession.hpp"
#include <iostream>

int main()
{
    using Slic3r::App::Browser::mac_login_callback;
    const std::string expected = "prusaslicer://login?code=Test123";
    unsigned checks = 0;
    for (const char* valid : {
            "prusaslicer://login?code=Test123", "prusaslicer://login/?code=Test123",
            "prusaslicer://login?state=demo&code=Test123", "prusaslicer://login?code=Test123&state=demo"}) {
        if (mac_login_callback(valid) != expected)
            return 1;
        ++checks;
    }
    for (const char* invalid : {
            "", "prusaslicer://login", "prusaslicer://login?", "prusaslicer://login?code=",
            "prusaslicer://login?error=access_denied", "prusaslicer://login?error=denied&code=Test",
            "prusaslicer://login?code=Test&error=denied", "prusaslicer://login?zipcode=Test",
            "prusaslicer://login?code=Test&code=Other", "prusaslicer://login?code=Test#fragment",
            "prusaslicer://open?code=Test", "prusaslicer://login.example?code=Test",
            "prusaslicer://login@other?code=Test", "prusaslicer://login/other?code=Test",
            "prusaslicer://login?code=Test%00", "prusaslicer://login?code=Test\n",
            "https://login?code=Test", "other://login?code=Test"}) {
        if (!mac_login_callback(invalid).empty())
            return 1;
        ++checks;
    }
    std::cout << checks << " macOS login URL checks passed\n";
}
