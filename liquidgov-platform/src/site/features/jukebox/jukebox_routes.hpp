#pragma once
// jukebox_routes.hpp: the jukebox feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a jukebox route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> jukebox_routes(Route& r);

// Route groups of jukebox_routes (answered in this order by the dispatcher):
std::optional<std::string> jukebox_routes_find(Route& r);  // searching, track meta, people and browsing
std::optional<std::string> jukebox_routes_lookup(Route& r);  // history, channel, oembed, listen and a person's jukebox page
std::optional<std::string> jukebox_routes_me(Route& r);  // adding, removing and settings for your own jukebox
std::optional<std::string> jukebox_routes_owner(Route& r);  // actions on a person's jukebox

}  // namespace liquidgov::site
