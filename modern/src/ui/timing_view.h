// New in ResolutionHub: timing diagram and link bandwidth check for a detailed resolution.
#pragma once
#include "DetailedResolutionClass.h"

namespace ui {

struct LinkLimit
{
	const char *name;
	double maxPixelClockMHz; // TMDS character rate limit (HDMI TMDS), 0 if not TMDS
	double payloadGbps;      // usable data rate after line coding
};
extern const LinkLimit Links[];
extern const int LinkCount;

// Data rate in Gbit/s for RGB / YCbCr 4:4:4 at the given bits per component.
double RequiredGbps(double pixelClockMHz, int bitsPerComponent);
// True when the mode fits the link uncompressed at the given depth.
bool LinkFits(const LinkLimit &link, double pixelClockMHz, int bitsPerComponent);

// Draws the H/V timing bars and the link table. Safe with invalid/incomplete timings.
void TimingInsights(DetailedResolutionClass &timing);

} // namespace ui
