#pragma once
// apps_page.hpp: the /apps body, joined from small fragment files (apps_page.cpp).
#include <string>

namespace liquidgov::site {

// Joins every *.html file in `dir`, in file-name order, into the /apps body. One fragment per app or section
// (assets/apps/10-liquidgov.html, 30-remember.html ...), so adding an app is adding one file. A missing folder gives "".
std::string apps_page_body(const std::string& dir);

}  // namespace liquidgov::site
