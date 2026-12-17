#ifndef SRE_GPU_H
#define SRE_GPU_H

// Includes ////////////////////////////////////////////////////////////////

#include "SRE_ResolutionList.h"
#include "SRE_Common.h"

// Enums ///////////////////////////////////////////////////////////////////

namespace SRE
{
	enum class GpuType
	{
		Invalid,
		Amd,
		Nvidia
	};
}

// Classes /////////////////////////////////////////////////////////////////

namespace SRE
{
	class Registry;

	class Gpu
	{
	public:

		////////////////////////////////////////////////////////////////////
		// Public //////////////////////////////////////////////////////////
		////////////////////////////////////////////////////////////////////

		// Functions ///////////////////////////////////////////////////////

		Gpu();

		bool operator<(const Gpu &other) const;
		bool operator>(const Gpu &other) const;
		bool operator<=(const Gpu &other) const;
		bool operator>=(const Gpu &other) const;

		bool Load(const std::wstring &id);
		bool IsSaved() const;
		bool Save();
		GpuType GetType() const;
		std::wstring GetId() const;
		std::wstring GetName() const;
		bool IsActive() const;
		bool IsModified() const;
		ResolutionList GetResolutionList() const;
		bool SetResolutionList(const ResolutionList &resolutionList);
		ResolutionList GetSavedResolutionList() const;
		ResolutionList GetDefaultResolutionList() const;

		////////////////////////////////////////////////////////////////////

	private:

		////////////////////////////////////////////////////////////////////
		// Private /////////////////////////////////////////////////////////
		////////////////////////////////////////////////////////////////////

		// Functions ///////////////////////////////////////////////////////

		bool LoadAmdModes(const Registry &registry, const std::wstring &name, std::basic_string<unsigned char> &modes) const;
		bool LoadAmd(const Registry &registry);
		bool LoadNvidia(const Registry &registry);
		bool SaveAmdModes(const Registry &registry, const std::wstring &name, const std::basic_string<unsigned char> &modes) const;
		bool SaveAmd(const Registry &registry);
		bool SaveNvidia(const Registry &registry);

		// Variables ///////////////////////////////////////////////////////

		GpuType type;
		std::wstring id;
		std::wstring name;
		bool active;
		ResolutionList resolutionList;
		ResolutionList savedResolutionList;
		ResolutionList defaultResolutionList;
		std::basic_string<unsigned char> amdBackup;
		std::basic_string<unsigned char> amdRestrictedBackup;
		std::wstring nvidiaBackup;
		bool backupExists;

		////////////////////////////////////////////////////////////////////
	};
}

////////////////////////////////////////////////////////////////////////////

#endif
