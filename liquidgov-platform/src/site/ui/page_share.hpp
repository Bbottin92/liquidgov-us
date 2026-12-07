#pragma once
// page_share.hpp: the share card (link preview) a page asks for (page_share.cpp).
#include "site/common.hpp"

namespace liquidgov::site {

// What a page wants shown when its link is shared (Facebook, X, chat apps). Each field is "" when the page does not ask,
// and the site-wide card (admin-edited preview) fills it. A page asks with <!--lg:share-title=...-->, <!--lg:share-desc=...-->
// and <!--lg:share-image=/assets/<name>.png--> in its body. Text is raw here: the caller escapes it for an attribute.
struct PageShare {
    std::string title, description, image_url;  // image_url is absolute (https://liquidgov.us/assets/...)
};

PageShare page_share(const std::string& body);

}  // namespace liquidgov::site
