// page_marker.cpp: reads <!--lg:name=value--> markers out of a page body.
#include "site/ui/page_marker.hpp"

namespace liquidgov::site {

std::string page_marker(const std::string& body, const std::string& name) {
    const std::string open = "<!--lg:" + name + "=";
    const std::size_t at = body.find(open);
    if (at == std::string::npos) return "";
    const std::size_t from = at + open.size();
    const std::size_t to = body.find("-->", from);
    return to == std::string::npos ? "" : body.substr(from, to - from);
}

bool plain_png_asset(const std::string& p) {
    const std::string dir = "/assets/";
    if (p.size() <= dir.size() + 4 || p.compare(0, dir.size(), dir) != 0) return false;
    if (p.compare(p.size() - 4, 4, ".png") != 0) return false;
    for (std::size_t i = dir.size(); i < p.size(); ++i) {
        const char c = p[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
        if (!ok) return false;
    }
    return p.find("..") == std::string::npos;
}

}  // namespace liquidgov::site
