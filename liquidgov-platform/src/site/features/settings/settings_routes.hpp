#pragma once
// settings_routes.hpp: the settings feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a settings route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> settings_routes(Route& r);

// Route groups of settings_routes (answered in this order by the dispatcher):
std::optional<std::string> settings_routes_pages(Route& r);  // the settings pages
std::optional<std::string> settings_routes_export(Route& r);  // the intro setting and the data export
std::optional<std::string> settings_routes_account(Route& r);  // sessions, password and hints
std::optional<std::string> settings_routes_privacy(Route& r);  // map, privacy, notify, blocks and account deletion

}  // namespace liquidgov::site
