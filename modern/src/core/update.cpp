#include "update.h"
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <mutex>
#include <thread>
#include "ui/app.h"

namespace update {

static std::mutex lock;
static std::string newer, url;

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

void Start(const std::string &repo)
{
	// Only owner/name characters reach the URL path.
	for (char c : repo)
		if (!isalnum((unsigned char)c) && !strchr("-_./", c))
			return;
	if (repo.empty() || repo.find('/') == std::string::npos)
		return;
	std::thread([repo] {
		std::wstring path = L"/repos/" + std::wstring(repo.begin(), repo.end()) + L"/releases/latest";
		std::string json = Get(path);
		std::string tag = JsonString(json, "tag_name");
		std::string link = JsonString(json, "html_url");
		std::string current = CRU_MODERN_VERSION;
		if (!tag.empty() && tag != current && tag != "v" + current)
		{
			std::lock_guard<std::mutex> guard(lock);
			newer = tag;
			url = link;
		}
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
