#include "Slic3r/App/WX/UrlProtocolRegistration.hpp"

namespace Slic3r::App::WX {

void register_prusaslicer_url()
{
    // Do not change the default handler on startup or at sign-in. XL+ asks
    // macOS to return the callback directly to its web authentication session.
}

} // namespace Slic3r::App::WX
