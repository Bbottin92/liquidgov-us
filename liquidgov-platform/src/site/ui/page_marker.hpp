#pragma once
// page_marker.hpp: values a page puts in its own body for the page frame to use (page_marker.cpp).
#include "site/common.hpp"

namespace liquidgov::site {

// The text of <!--lg:<name>=VALUE--> in `body` ("" when absent). The same comment form as <!--lg:no-drop-->.
std::string page_marker(const std::string& body, const std::string& name);

// "/assets/" + a plain file name (letters, digits, dot, dash, underscore) ending in .png: the only image paths a marker may name.
bool plain_png_asset(const std::string& path);

}  // namespace liquidgov::site
