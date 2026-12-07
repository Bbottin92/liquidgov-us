#pragma once
// feed_routes.hpp: the feed feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a feed route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> feed_routes(Route& r);

// Route groups of feed_routes (answered in this order by the dispatcher):
std::optional<std::string> feed_routes_view(Route& r);  // share target and the feed page
std::optional<std::string> feed_routes_posts(Route& r);  // post media, a post's page, reposts and post actions
std::optional<std::string> feed_routes_compose(Route& r);  // the feed mix setting and posting to the feed

}  // namespace liquidgov::site
