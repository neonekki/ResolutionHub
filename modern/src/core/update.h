// Optional GitHub release check (off unless a repository is set in Settings).
#pragma once
#include <string>

#define CRU_MODERN_VERSION "2.1.0" // ResolutionHub version

namespace update {
// Starts a background request for https://api.github.com/repos/<repo>/releases/latest.
void Start(const std::string &repo);
// Empty until the request finishes; then the latest tag if it differs from this version.
std::string NewerTag();
std::string ReleaseUrl();
} // namespace update
