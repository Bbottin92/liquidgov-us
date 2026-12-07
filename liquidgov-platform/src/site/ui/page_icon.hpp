#pragma once
// page_icon.hpp: the browser tab icon a page asks for (page_icon.cpp).
#include "site/common.hpp"

namespace liquidgov::site {

// The <link rel="icon"> for a page. A page picks its own icon by putting <!--lg:icon=/assets/<name>.png--> in its body
// (only a PNG under /assets/ with a plain name is accepted); every other page gets the site's /favicon.svg.
std::string page_icon_link(const std::string& body);

}  // namespace liquidgov::site
