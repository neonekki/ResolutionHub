#include "edid_file.h"
#include <cstdio>
#include <cstring>

namespace edidfile {

static const unsigned char Header[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
static const unsigned char Magic[8] = {0x71, 0x42, 0x12, 0x83, 0x54, 0x24, 0x95, 0x66}; // CRU installer data tag

static bool ChecksumOk(const unsigned char *block)
{
	unsigned char sum = 0;
	for (int i = 0; i < 128; i++)
		sum += block[i];
	return sum == 0;
}

std::string DisplayId(const unsigned char *e)
{
	char id[8];
	int m = e[8] << 8 | e[9];
	std::snprintf(id, sizeof id, "%c%c%c%04X", '@' + ((m >> 10) & 31), '@' + ((m >> 5) & 31), '@' + (m & 31), e[11] << 8 | e[10]);
	return id;
}

bool Read(const std::string &path, std::vector<unsigned char> &edid, std::string &error)
{
	FILE *file = std::fopen(path.c_str(), "rb");
	if (!file)
	{
		error = "Cannot open " + path;
		return false;
	}
	std::vector<unsigned char> data;
	unsigned char buffer[65536];
	size_t n;
	while ((n = std::fread(buffer, 1, sizeof buffer, file)) > 0 && data.size() < (64u << 20))
		data.insert(data.end(), buffer, buffer + n);
	std::fclose(file);

	size_t start = std::string::npos;
	if (data.size() >= 128 && std::memcmp(data.data(), Header, 8) == 0)
		start = 0;
	else if (data.size() >= 2 && data[0] == 'M' && data[1] == 'Z')
		for (size_t i = 0; i + 8 + 128 <= data.size(); i++)
			if (std::memcmp(&data[i], Magic, 8) == 0 && std::memcmp(&data[i + 8], Header, 8) == 0)
			{
				start = i + 8;
				break;
			}
	if (start == std::string::npos)
	{
		error = "No EDID found. Use a .bin/.dat file or an installer .exe exported by CRU.";
		return false;
	}
	int blocks = 1 + data[start + 126];
	int available = (int)((data.size() - start) / 128);
	if (blocks > available)
		blocks = available; // keep the extension blocks that are there
	edid.assign(data.begin() + start, data.begin() + start + blocks * 128);
	if (!ChecksumOk(edid.data()))
	{
		error = "EDID base block checksum is invalid.";
		return false;
	}
	return true;
}

bool SelfTest()
{
	unsigned char e[128] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x0E, 0x55, 0x34, 0x12};
	return DisplayId(e) == "CRU1234";
}

} // namespace edidfile
