#include <mods/P2M.h>
#include <Host.h>
#include <common/FileSystem.h>
#include <common/Path.h>
#include <Config.h>
#include <common/StringUtil.h>

namespace P2M
{

	//unused, left as a POC - see comments in parseP2MHeader
	void parseP2Mv1(p2m_header_v1& hd_v1, p2m_header& hd)
	{
		hd.p2m_magic[0] = 0x50;
		hd.p2m_magic[1] = 0x32;
		hd.p2m_magic[2] = 0x4D;
		hd.p2m_magic[3] = 0x11;
		hd.version = hd_v1.version;
		hd.reserved[0] = 0;
		hd.reserved[1] = 0;
		hd.file_count = hd_v1.file_count;
		hd.tex_file_count = 0;
		hd.meta_offset = hd_v1.meta_offset;
		hd.meta_size = hd_v1.meta_size;
		hd.path_offset = hd_v1.path_offset;
		hd.path_size = hd_v1.path_size;
		hd.type_offset = hd_v1.type_offset;
		hd.type_size = hd_v1.type_size;
		hd.size_offset = hd_v1.size_offset;
		hd.size_size = hd_v1.size_size;
		hd.body_offset = hd_v1.body_offset;
		hd.body_size = hd_v1.body_size;
		hd.tex_path_offset = 0;
		hd.tex_path_size = 0;
		hd.tex_size_offset = 0;
		hd.tex_size_size = 0;
		hd.tex_body_offset = 0;
		hd.tex_body_size = 0;
		return;
	}

	bool parseP2MHeader(FILE* stream, p2m_header& hd)
	{
		//make sure at beginning of file
		std::fseek(stream, 0, SEEK_SET);

		u32 p2m_magic;
		std::fread(&p2m_magic, 4, 1, stream);
		if (p2m_magic != 290271824)
		{ //its not a p2m file!!!
			Host::AddKeyedOSDMessage("bad_p2m_warning", "Invalid P2M file.", Host::OSD_WARNING_DURATION);
			return false;
		}
		u16 p2m_version;
		std::fread(&p2m_version, 2, 1, stream);

		if (p2m_version < 4) //backwards compatibility
		{
			Host::AddKeyedOSDMessage("bad_p2m_warning", "Unsupported P2M version. Please use a v4 P2M.", Host::OSD_WARNING_DURATION);
			return false;

			//p2m v3 and below stored strings as null terminated instead of length prefixed, which resulted
			//in much worse performance on reads. Unsupported for this reason.

			//p2m v1, v2 have a bug where all file.type are put down as 0
			//a workaround could be made with manually reading the file extensions from the path
			//however v1,v2 are indev p2m versions so supporting these isnt necessary

			//commented out below is how v1,v2 would be parsed if the bug didnt exist
			//left as a proof of concept for how we will deal with backwards compatibility in the future
			/*
		p2m_header_v1 hd_v1;
		std::fseek(stream, 0, SEEK_SET);
		std::fread(&hd_v1, sizeof(p2m_header_v1), 1, stream);
		parseP2Mv1(hd_v1, hd);
		*/
		}
		else if (p2m_version > 4) //FUTURE! FUUTUUURE! FUUUUTUUUURE!
		{
			Host::AddKeyedOSDMessage("bad_p2m_warning", "Unsupported P2M version - too new. Consider updating, or use a v4 P2M.", Host::OSD_WARNING_DURATION);
			return false;
		}
		else
		{
			std::fseek(stream, 0, SEEK_SET);
			std::fread(&hd, sizeof(p2m_header), 1, stream);
		}
		return true;
	}

	mod_file GetP2MFile(FILE* stream, p2m_header& hd, int index)
	{
		mod_file file;

		//read
		int off = 0; //ftell(stream);
		u8 len;
		for (int i = 0; i < index; i++)
		{
			std::fseek(stream, hd.path_offset + off, SEEK_SET);
			std::fread(&len, sizeof(len), 1, stream);
			off += len + 1;
		}
		std::fseek(stream, hd.path_offset + off, SEEK_SET);
		std::fread(&len, sizeof(len), 1, stream);
		std::string path(len, '\0');
		std::fread(&path[0], 1, len, stream);

		file.path = path;

		//read type
		std::fseek(stream, hd.type_offset + (sizeof(u16) * index), SEEK_SET);
		ModType type;
		std::fread(&type, sizeof(u16), 1, stream);
		file.type = type;

		//read size/pos
		std::fseek(stream, hd.size_offset + ((sizeof(u32) * 2) * index), SEEK_SET);
		u32 size;
		u32 pos;
		std::fread(&size, sizeof(u32), 1, stream);
		std::fread(&pos, sizeof(u32), 1, stream);
		file.size = size;
		file.pos = pos;

		return file;
	}
	mod_file GetP2MFile(FILE* stream, p2m_header& hd, std::string path)
	{
		mod_file file;
		if (!parseP2MHeader(stream, hd))
			return file;

		std::fseek(stream, hd.path_offset, SEEK_SET);

		int i = 0;
		u8 len;
		bool found = false;
		for (i; i < hd.file_count; i++)
		{
			std::fread(&len, sizeof(len), 1, stream);
			std::string found_path(len, '\0');
			std::fread(&found_path[0], 1, len, stream);
			if (StringUtil::compareNoCase(found_path, path))
			{
				found = true;
				break;
			}
		}
		if (!found)
			return file;

		file.path = path;

		//read type
		std::fseek(stream, hd.type_offset + (sizeof(u16) * i), SEEK_SET);
		ModType type;
		std::fread(&type, sizeof(u16), 1, stream);
		file.type = type;

		//read size/pos
		std::fseek(stream, hd.size_offset + ((sizeof(u32) * 2) * i), SEEK_SET);
		u32 size;
		u32 pos;
		std::fread(&size, sizeof(u32), 1, stream);
		std::fread(&pos, sizeof(u32), 1, stream);
		file.size = size;
		file.pos = pos;

		return file;
	}

	std::vector<mod_file> GetP2MFiles(FILE* stream, p2m_header& hd)
	{

		std::vector<mod_file> files;
		if (!parseP2MHeader(stream, hd))
			return files;

		int off = 0;
		for (int i = 0; i < hd.file_count; i++)
		{
			mod_file file;

			//read path
			u8 len;
			std::fseek(stream, hd.path_offset + off, SEEK_SET);
			std::fread(&len, sizeof(len), 1, stream);
			std::string path(len, '\0');
			std::fread(&path[0], 1, len, stream);

			off += len + 1;
			file.path = path;

			//read type
			std::fseek(stream, hd.type_offset + (sizeof(u16) * i), SEEK_SET);
			ModType type;
			std::fread(&type, sizeof(u16), 1, stream);
			file.type = type;

			//read size/pos
			std::fseek(stream, hd.size_offset + ((sizeof(u32) * 2) * i), SEEK_SET);
			u32 size;
			u32 pos;
			std::fread(&size, sizeof(u32), 1, stream);
			std::fread(&pos, sizeof(u32), 1, stream);
			file.size = size;
			file.pos = pos;

			files.push_back(file);
		}
		return files;
	}
	std::vector<mod_file> GetP2MFiles(FILE* stream, std::string modpath)
	{
		p2m_header hd;
		return GetP2MFiles(stream, hd);
	}
	std::vector<mod_file> GetP2MFiles(std::string modpath)
	{
		const auto fp = FileSystem::OpenManagedCFile(modpath.c_str(), "rb");
		p2m_header hd;
		return GetP2MFiles(fp.get(), hd);
	}
	std::vector<mod_file> GetP2MFilesByModName(std::string modname)
	{
		std::string filename = GetP2MPathFromModName(modname);
		return GetP2MFiles(filename);
	}

	// mod_file GetP2MFileByEntry(std::pair<std::string, std::string> entry)
	// {
	// 	std::string filename = GetP2MPathFromModName(entry.second);
	// 	const auto fp = FileSystem::OpenManagedCFile(filename.c_str(), "rb");
	// 	p2m_header hd;
	// 	parseP2MHeader(fp.get(), hd);
	// 	return GetP2MFile(fp.get(), hd, entry.first);
	// }

	/// <summary>
	/// Copies mod file data from P2M to destination file
	/// </summary>
	/// <param name="stream"></param>
	/// <param name="file"></param>
	/// <returns></returns>
	//bool CopyModFileFromP2M(FILE* stream, P2M::mod_file file, std::string modname, bool enabled)
	//{
	//	std::string real_path;
	//	real_path = GetInstalledModFilePath(modname, file.path);
	//
	//	std::string real_path_folder = std::string(Path::GetDirectory(real_path));
	//
	//	std::fseek(stream, file.pos, SEEK_SET);
	//
	//	FileSystem::EnsureDirectoryExists(real_path_folder.c_str(), true);
	//	const auto newfp = FileSystem::OpenManagedCFile(real_path.c_str(), "w+b");
	//	if (!newfp)
	//		return false;
	//	const auto new_stream = newfp.get();
	//
	//	return copyStream(stream, new_stream, file.size);
	//}

	//bool ExtractTexFilesFromP2M(FILE* stream, std::string modname, std::vector<P2M::tex_file> tex_files)
	//{
	//	//copy texture files from the p2m
	//	std::string destination_folder = GetTexUnloadDirectory(modname);
	//	FileSystem::EnsureDirectoryExists(destination_folder.c_str(), true);

	//	for (P2M::tex_file file : tex_files)
	//	{
	//		std::fseek(stream, file.pos, SEEK_SET);

	//		std::string destination_file = Path::Combine(destination_folder, file.path);

	//		const auto newfp = FileSystem::OpenManagedCFile(destination_file.c_str(), "w+b");
	//		const auto new_stream = newfp.get();

	//		copyStream(stream, new_stream, file.size);
	//	}

	//	return true;
	//}
	//bool ExtractTexFilesFromP2M(std::string modname)
	//{
	//	std::string filename = P2M::GetP2MPathFromModName(modname);
	//	const auto fp = FileSystem::OpenManagedCFile(filename.c_str(), "rb");
	//	P2M::p2m_header hd;
	//	std::vector<P2M::tex_file> tex_files = GetP2MTexFiles(fp.get(), hd);

	//	return ExtractTexFilesFromP2M(fp.get(), modname, tex_files);
	//}

	std::vector<tex_file> GetP2MTexFiles(FILE* stream, p2m_header& hd)
	{
		std::vector<tex_file> tex_files;

		for (int i = 0; i < hd.tex_file_count; i++)
		{
			tex_file tex_file;
			//read
			int off = 0; //ftell(stream);
			u8 len;
			for (int i2 = 0; i2 < i; i2++)
			{
				std::fseek(stream, hd.tex_path_offset + off, SEEK_SET);
				std::fread(&len, sizeof(len), 1, stream);
				off += len + 1;
			}
			std::fseek(stream, hd.tex_path_offset + off, SEEK_SET);
			std::fread(&len, sizeof(len), 1, stream);
			std::string path(len, '\0');
			std::fread(&path[0], 1, len, stream);

			tex_file.path = path;

			//read size/pos
			std::fseek(stream, hd.tex_size_offset + (8 * i), SEEK_SET);
			u32 size;
			u32 pos;
			std::fread(&size, sizeof(u32), 1, stream);
			std::fread(&pos, sizeof(u32), 1, stream);
			tex_file.size = size;
			tex_file.pos = pos;

			tex_files.push_back(tex_file);
		}
		return tex_files;
	}

	std::string GetP2MPathFromModName(std::string modname)
	{
		return Path::Combine(EmuFolders::PTR2InstalledMods, modname);
	}
} // namespace P2M