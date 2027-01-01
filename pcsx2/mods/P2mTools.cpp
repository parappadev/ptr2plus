#include <common/FileSystem.h>
#include <pcsx2/Config.h>

#include <fstream>
#include <common/Path.h>

#include "Memory.h"

#include "Common.h"
#include "PTR2Common.h"
#include <common/StringUtil.h>
#include <pcsx2/mods/ActiveMods.h>
#include <pcsx2/mods/P2M.h>
#include <pcsx2/mods/PriorityList.h>
#include <pcsx2/Host.h>
#include <pcsx2/VMManager.h>
#include "common/SettingsInterface.h"
#include <MTGS.h>
#include <GS/Renderers/HW/GSTextureReplacements.h>
using namespace PTR2;

bool IsP2M(const char* filename);

bool files_to_delete;
std::string g_loading = "";

struct STDAT_DAT
{
	u32 id; //i think
	char section_name[4];
	float bpm;
	u32 null;
	u32 olm_addr1;
	u32 olm_addr2;
	u32 olm_addr3;
	FILE_STR file1; //e.g int, if file = vs08vs0.int , end
	FILE_STR file2; //e.g c wp2
	FILE_STR file3; //e.g g wp2
	FILE_STR file4; //e.g ba wp2
	u32 olm_addr4; //null for cutscenes/boxy 
};

struct olm_struct
{
	FILE_STR file; //if ST00 end
	u32 unk;
	u32 unk_olm_addr;
	u32 stage_name_pos; //if TITLE end
};

/*
file map
0007ff70 RAM: 0017EF70
FILE_STR logo int
u32 null
FILE_STR stmenu int
u32 null
FILE_STR EXT00 - EXT09 wp2

*/


static_assert(sizeof(sceCdlFILE) == 0x24, "sceCdlFILE struct not packed to 0x24 bytes");
static_assert(sizeof(FILE_STR) == 0x2C, "FILE_STR struct not packed to 0x2C bytes");
static_assert(sizeof(STDAT_DAT) == 0xD0, "STDAT_DAT struct not packed to 0xD0 bytes");
static_assert(sizeof(olm_struct) == 0x38, "olm_struct struct not packed to 0x38 bytes");


//bool copyStream(FILE* from, FILE* to, int size)
//{
//	//streams must be set up at correct positions
//
//	const int buf_size = 4096;
//	u8 buf[buf_size];
//	int total_copied = buf_size;
//	while (size > total_copied)
//	{
//
//		std::fread(&buf, sizeof(buf[0]), buf_size, from);
//		std::fwrite(&buf, sizeof(buf[0]), buf_size, to);
//		total_copied += buf_size;
//	}
//	std::fread(&buf, size + buf_size - total_copied, 1, from);
//	std::fwrite(&buf, size + buf_size - total_copied, 1, to);
//
//	return true;
//}
//bool readBytes(u32& mem, void* dst, u32 size)
//{
//	if (vtlb_memSafeReadBytes(mem, dst, size))
//	{
//		mem += size;
//		return true;
//	}
//	return false;
//}
bool toggleTexReplacementSetting(bool new_value)
{
	std::string section = "EmuCore/GS";
	std::string key = "LoadTextureReplacements";

	SettingsInterface* bsi = Host::Internal::GetBaseSettingsLayer();
	bool value = bsi->GetBoolValue(section.c_str(), key.c_str(), false);
	if (value == new_value)
	{
		return true;
	}
	else
	{
		bsi->SetBoolValue(section.c_str(), key.c_str(), new_value);
		Host::RunOnCPUThread([]() { VMManager::ApplySettings(); });
	}
	return true;
}

bool PriorityRemove(std::string modname)
{
	std::vector<std::string> priorities = PriorityList::Get();
	PriorityList::Remove(modname);
	priorities = PriorityList::Get();
	return true;
}
bool PriorityAdd(std::string modname, int newIndex)
{
	std::vector<std::string> priorities = PriorityList::Get();
	PriorityList::Add(modname, newIndex);
	priorities = PriorityList::Get();
	return true;
}
bool PriorityPush(std::string modname)
{
	std::vector<std::string> priorities = PriorityList::Get();
	PriorityList::Push(modname);
	return true;
}

void ReloadTextureReplacments()
{
	MTGS::RunOnGSThread([]() {
		if (VMManager::HasValidVM())
			GSTextureReplacements::ReloadReplacementMap();
	});

	//ensure setting is on
	toggleTexReplacementSetting(true);
}

bool StartUpApplyActiveMods()
{
	std::vector<std::pair<std::string, std::string>> activeModCache = ActiveMods::GetFromFile();
	int file_count = activeModCache.size();

	ReloadTextureReplacments();
	return true;
}

bool refreshPriorityList() //ReloadTextureReplacments() should be called after this
{
	std::vector<std::string> list = PriorityList::Get();
	for (std::string mod : list)
	{
		if (!ActiveMods::ContainsMod(mod))
			PriorityRemove(mod);
	}
	return true;
}

bool toggleMod(std::string filename, bool enable)
{
	g_loading = filename;
	std::string mod = Path::GetFileName(filename).data();

	if (enable)
	{
		//get files of mod
		std::vector<P2M::mod_file> mod_files = P2M::GetP2MFilesByModName(mod);
		std::vector<std::pair<std::string, std::string>> entries;
		for (P2M::mod_file file : mod_files)
		{
			std::pair<std::string, std::string> entry(file.path, mod);
			entries.push_back(entry);
		}
		
		//add to active mods list
		ActiveMods::AddMultiple(entries);

		//add to prioritylist
		PriorityPush(mod);
	}
	else
	{
		//get files of mod
		std::vector<std::string> paths;
		ActiveMods::GetPaths(mod, paths);

		//remove from active mods list
		ActiveMods::RemoveMod(mod);

		//remove from prioritylist (also unloads texs
		PriorityRemove(mod);
	
	}
	ReloadTextureReplacments();
	g_loading = "";
	return true;
}

//when priorities have been reordered, reset active mods
//should not be called if mods have been removed/added
bool RefreshMods() 
{
	std::vector<std::string> priorities = PriorityList::Get();
	int mod_count = priorities.size();
	
	//get list of mod entries after priorities
	std::map<std::string, std::string> entries; //we dont need order but map is probably better than unordered anyway
	for (int i = mod_count - 1; i > -1; i--) //iterate lowest priority first
	{
		std::string modname = priorities[i];
		std::vector<P2M::mod_file> files = P2M::GetP2MFilesByModName(modname);
		for (P2M::mod_file file : files)
		{
			entries.insert_or_assign(file.path, modname);
		}
	}

	//set our new active mod entries and refresh priority list - for ui
	ActiveMods::Set(std::vector<std::pair<std::string, std::string>>(entries.begin(), entries.end()));
	refreshPriorityList();
	ReloadTextureReplacments();

	return true;
}

//for reordering prioritiy
bool AdjustModPriority(std::string modname, int newIndex)
{
	PriorityRemove(modname);
	PriorityAdd(modname, newIndex);
	return RefreshMods();
}
bool IsP2M(const char* filename)
{
	const auto fp = FileSystem::OpenManagedCFile(filename, "rb");
	if (!fp)
	{
		Host::AddKeyedOSDMessage("bad_open", "Error opening: " + std::string(filename), Host::OSD_WARNING_DURATION);
		return false;
	}

	std::string filename_dir = (std::string)Path::StripExtension(filename);

	P2M::p2m_header hd;

	if (!parseP2MHeader(fp.get(), hd))
		return false;

	return true;
}
bool IsP2M(const char* filename, std::string& title, std::string& author, std::string& description, bool& enabled)
{
	const auto fp = FileSystem::OpenManagedCFile(filename, "rb");
	if (!fp)
		return false;

	std::string filename_dir = (std::string)Path::StripExtension(filename);

	char p2m_magic[4] = {0x50, 0x32, 0x4D, 0x11};

	P2M::p2m_header hd;

	if (!parseP2MHeader(fp.get(), hd))
		return false;
	if (std::strncmp(hd.p2m_magic, p2m_magic, 4) != 0)
		return false; //if magic not found, return false

	//read title, author, description

	//change this to fgets probably. no dont lol fgets has terrible perforamnce. ifstream is fine and good.
	std::ifstream file;
	file.open(filename);
	if (!file.is_open()) return false;
	file.seekg(hd.meta_offset, file.beg);

	u8 len;
	file.read((char*)&len, sizeof(len));
	title = std::string(len, '\0');
	file.read(&title[0], len);

	file.read((char*)&len, sizeof(len));
	author = std::string(len, '\0');
	file.read(&author[0], len);

	file.read((char*)&len, sizeof(len));
	description = std::string(len, '\0');
	file.read(&description[0], len);
	
	return true;
}

bool SaveStateBase::activeModsFreeze()
{

	//dont need to save the actual "activemods" object, save priority list instead

	if (!FreezeTag("activeMods"))
	{
		//workaround so that old save states still load
		Console.Error("PTR2PLUS Warning: You are trying to load a save state that wasn't made in ptr2plus, this may cause issues.");
		m_idx -= 32;
		//TODO: unload all mods here
		m_error = false;
		return false;
	}
	std::vector<std::string> current_priorities = PriorityList::Get();
	int current_count = current_priorities.size();
	std::vector<std::string> priorities;

	//if saving
	if (!IsLoading())
	{
		Freeze(current_count);
		for (int i = 0; i < current_count; i++)
		{
			FreezeString(current_priorities[i]);
		}
		return true;
	}
	else
	{
		Freeze(current_count);
		for (int i = 0; i < current_count; i++)
		{
			std::string priority = "";
			FreezeString(priority);
			priorities.push_back(priority);
		}

		//the following code uses a similar logic to RefreshMods():
		//filter mod files by priority and reset active mods

		int mod_count = priorities.size();

		//get list of mod entries after priorities
		std::map<std::string, std::string> entries; //we dont need order but map is probably better than unordered anyway
		for (int i = mod_count - 1; i > -1; i--) //iterate lowest priority first
		{
			std::string modname = priorities[i];
			std::vector<P2M::mod_file> files = P2M::GetP2MFilesByModName(modname);
			for (P2M::mod_file file : files)
			{
				entries.insert_or_assign(file.path, modname);
				//entries.push_back(entry);
			}
		}

		PriorityList::Save(priorities);
		ActiveMods::Set(std::vector<std::pair<std::string, std::string>>(entries.begin(), entries.end()));
		ReloadTextureReplacments();

	}
	return true;
}