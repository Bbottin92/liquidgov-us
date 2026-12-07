#pragma once
// profile_routes.hpp: the profile feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a profile route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> profile_routes(Route& r);

// Route groups of profile_routes (answered in this order by the dispatcher):
std::optional<std::string> profile_routes_me(Route& r);  // your own profile page
std::optional<std::string> profile_routes_page(Route& r);  // a person's public page
std::optional<std::string> profile_routes_edit(Route& r);  // saving your profile, css and picture

}  // namespace liquidgov::site
