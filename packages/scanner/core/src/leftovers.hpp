#pragma once

#include "blocks.hpp"
#include "page.hpp"

#include <vector>

namespace butir::scanner {

// Tells whether print that is sized and spaced like options stands outside all blocks. It
// does not read letters, because letters that did not read well are how a block gets lost.
bool hasLeftoverOptions(const Page& page, const std::vector<Block>& blocks);

}
