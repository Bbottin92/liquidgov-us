// page_share.cpp: reads a page's own share-card choices from its body markers.
// Brandon 2026-12-06: a shared liquidgov.us/remember link shows the remEMBERer logo, like a Facebook link preview.
#include "site/ui/page_share.hpp"

#include "site/ui/page_marker.hpp"

namespace liquidgov::site {

PageShare page_share(const std::string& body) {
    PageShare s;
    s.title = page_marker(body, "share-title");
    s.description = page_marker(body, "share-desc");
    const std::string img = page_marker(body, "share-image");
    if (plain_png_asset(img)) s.image_url = "https://liquidgov.us" + img;
    return s;
}

}  // namespace liquidgov::site
