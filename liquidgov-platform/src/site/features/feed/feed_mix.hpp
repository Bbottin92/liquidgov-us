#pragma once
// feed_mix.hpp: the feed's mix-in helpers (feed_mix.cpp).
#include "site/common.hpp"
#include "liquidgov/platform/records/prefs.hpp"

namespace liquidgov::site {

bool mixable_view(const std::string& v);
int mix_every_for(const FeedMix& m, const std::string& view);
std::string mix_name(int every);
std::string mix_menu(const FeedMix& m, const std::string& view);

}  // namespace liquidgov::site
