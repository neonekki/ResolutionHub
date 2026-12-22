// Optional GitHub release check (off unless a repository is set in Settings).
#pragma once
#include <string>

#define CRU_MODERN_VERSION "2.2.0" // ResolutionHub version

namespace update {
// Starts a background request for https://api.github.com/repos/<repo>/releases/latest.
// announce: also report "up to date" and failures through TakeMessage.
void Start(const std::string &repo, bool announce = false);
bool IsNewer(const std::string &tag, const std::string &current); // compares version numbers
std::string TakeMessage(); // result of an announced check, once
// Empty until the request finishes; then the latest tag if it is newer than this version.
std::string NewerTag();
std::string ReleaseUrl();
} // namespace update
