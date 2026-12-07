// page_icon.cpp: picks the tab icon for a page: the one it asks for with <!--lg:icon=...-->, else the site's own.
// Brandon 2026-12-06: the liquidgov.us/remember tab shows the remEMBERer icon, not LiquidGov's drop.
#include "site/ui/page_icon.hpp"

#include "site/ui/page_marker.hpp"

namespace liquidgov::site {

std::string page_icon_link(const std::string& body) {
    const std::string path = page_marker(body, "icon");
    if (!plain_png_asset(path)) return "<link rel=\"icon\" href=\"/favicon.svg\" type=\"image/svg+xml\">";
    return "<link rel=\"icon\" href=\"" + path + "\" type=\"image/png\">";
}

}  // namespace liquidgov::site
