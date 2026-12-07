#pragma once
// mail_routes.hpp: the mail feature's HTTP routes (split out of handle(); see site/router.cpp).
#include "site/core/route.hpp"

namespace liquidgov::site {

// The response for a mail route, or nullopt when the request is not one of this feature's routes.
std::optional<std::string> mail_routes(Route& r);

// Route groups of mail_routes (answered in this order by the dispatcher):
std::optional<std::string> mail_routes_read(Route& r);  // the mail pages, unread count, panel and attachments
std::optional<std::string> mail_routes_group_page(Route& r);  // a group conversation page
std::optional<std::string> mail_routes_send(Route& r);  // sending a message and creating a group
std::optional<std::string> mail_routes_group_post(Route& r);  // posting inside a group conversation

}  // namespace liquidgov::site
