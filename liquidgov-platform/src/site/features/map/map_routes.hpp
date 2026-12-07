#pragma once
// map_routes.hpp: the map feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a map route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> map_routes(Route& r);

// Route groups of map_routes (answered in this order by the dispatcher):
std::optional<std::string> map_routes_pages(Route& r);  // the map and the problems pages and their actions
std::optional<std::string> map_routes_node(Route& r);  // a pain page, map instance css, search and one node
std::optional<std::string> map_routes_city(Route& r);  // the city list and city pages

}  // namespace liquidgov::site
