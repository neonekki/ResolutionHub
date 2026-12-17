// Reads EDID bytes from files for the command line installer.
#pragma once
#include <string>
#include <vector>

namespace edidfile {
// .bin/.dat raw EDID, or an exported CRU installer .exe (magic-tagged data).
bool Read(const std::string &path, std::vector<unsigned char> &edid, std::string &error);
// Registry display ID ("GSM5B7F") from EDID bytes 8 to 11.
std::string DisplayId(const unsigned char *edid);
bool SelfTest();
} // namespace edidfile
