#pragma once

#include "alignment.hpp"
#include "butir/reading.hpp"
#include "image.hpp"
#include "pen.hpp"

#include <vector>

namespace butir::scanner {

// Checks that a photo shows the form of the saved layout, all of it, and nothing more.

// The places next to the printed options, where a longer version of the form has more of them.
std::vector<std::vector<Box>> placesBeside(const std::vector<Question>& questions);

// Tells whether options are printed at these places. The positions are in the ink image.
bool holdsOptions(const InkImage& ink, const std::vector<Box>& places, const std::vector<PrintLook>& looks);

// Tells whether there is surely nothing like an option. A blurred photo may leave that open.
bool areEmpty(const InkImage& ink, const std::vector<Box>& places, const std::vector<PrintLook>& looks);

// Tells whether a row of options stands right of all the saved ones. That is one more block,
// too far away to know its exact place. `page` has the marks of the upright page.
bool hasBlockBeside(const InkImage& ink, const std::vector<PrintedMark>& page, const Homography& pageToInk,
                   const SavedLayout& saved, const SheetMap& map, const std::vector<PrintLook>& looks);

// Tells whether no other way to lay the saved sheet over the page fits about as well.
bool isSurelyAligned(const Alignment& alignment, const PenTable& table, const std::vector<PrintShape>& saved);

// The positions are in the photo.
bool isCutOff(const Layout& layout, const GrayImageView& photo);

// Tells whether every question has its options where the layout says, and all A look alike, as
// do all B, and so on. On another form the places hold a mix of print and paper.
bool showsOptions(const PenTable& table);

// Tells whether most digits of every column look like the same digits in the other columns.
bool showsDigits(const PenTable& table);

}
