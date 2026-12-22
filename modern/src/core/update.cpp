#include "update.h"
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <mutex>
#include <thread>
#include <utility>
#include "ui/app.h"

namespace update {

static std::mutex lock;
static std::string newer, url, message;

static std::string Get(const std::wstring &path)
{
	std::string body;
	HINTERNET session = WinHttpOpen(L"ResolutionHub-Updater", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
	HINTERNET connect = session ? WinHttpConnect(session, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
	HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr;
	if (request && WinHttpSendRequest(request, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr))
	{
		DWORD size;
		char buffer[4096];
		while (WinHttpReadData(request, buffer, sizeof buffer, &size) && size > 0 && body.size() < (1 << 20))
			body.append(buffer, size);
	}
	if (request) WinHttpCloseHandle(request);
	if (connect) WinHttpCloseHandle(connect);
	if (session) WinHttpCloseHandle(session);
	return body;
}

// Minimal extraction of a top-level "key": "value" string from the release JSON.
static std::string JsonString(const std::string &json, const char *key)
{
	std::string needle = std::string("\"") + key + "\"";
	size_t at = json.find(needle);
	if (at == std::string::npos)
		return "";
	at = json.find('"', json.find(':', at + needle.size()) + 1);
	size_t end = at == std::string::npos ? at : json.find('"', at + 1);
	return end == std::string::npos ? "" : json.substr(at + 1, end - at - 1);
}

bool IsNewer(const std::string &tag, const std::string &current)
{
	const char *a = tag.c_str(), *b = current.c_str();
	while (*a && !isdigit((unsigned char)*a))
		a++;
	for (int part = 0; part < 4; part++)
	{
		char *endA, *endB;
		unsigned long x = strtoul(a, &endA, 10), y = strtoul(b, &endB, 10);
		if (x != y)
			return x > y;
		a = *endA == '.' ? endA + 1 : "";
		b = *endB == '.' ? endB + 1 : "";
	}
	return false;
}

static void SetMessage(const std::string &text)
{
	std::lock_guard<std::mutex> guard(lock);
	message = text;
}

std::string TakeMessage()
{
	std::lock_guard<std::mutex> guard(lock);
	return std::exchange(message, "");
}

void Start(const std::string &repo, bool announce)
{
	bool valid = std::count(repo.begin(), repo.end(), '/') == 1 && repo.front() != '/' && repo.back() != '/';
	// Only owner/name characters reach the URL path.
	for (char c : repo)
		if (!isalnum((unsigned char)c) && !strchr("-_./", c))
			valid = false;
	if (!valid)
	{
		if (announce)
			SetMessage("Enter the repository as owner/name.");
		return;
	}
	std::thread([repo, announce] {
		std::wstring path = L"/repos/" + std::wstring(repo.begin(), repo.end()) + L"/releases/latest";
		std::string json = Get(path);
		std::string tag = JsonString(json, "tag_name");
		if (IsNewer(tag, CRU_MODERN_VERSION))
		{
			std::lock_guard<std::mutex> guard(lock);
			newer = tag;
			url = "https://github.com/" + repo + "/releases/latest";
		}
		else if (announce)
			SetMessage(tag.empty() ? "Update check failed. No connection, or no public release in that repository." : "ResolutionHub is up to date.");
		AppWake();
	}).detach();
}

std::string NewerTag()
{
	std::lock_guard<std::mutex> guard(lock);
	return newer;
}

std::string ReleaseUrl()
{
	std::lock_guard<std::mutex> guard(lock);
	return url;
}

} // namespace update
