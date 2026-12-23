#pragma once

namespace P2M
{
	#pragma pack(push, 1)
	//backwards compatiblity - not enabled
	struct p2m_header_v1 //v1, v2
	{
		char p2m_magic[4];
		u16 version;
		u16 file_count;
		char reserved[8];
		u32 meta_offset;
		u32 meta_size;
		u32 path_offset;
		u32 path_size;
		u32 type_offset;
		u32 type_size;
		u32 size_offset;
		u32 size_size;
		u32 body_offset;
		u32 body_size;
		char reserved2[8];
	};

	struct p2m_header //v3, v4
	{
		char p2m_magic[4];
		u16 version;
		char reserved[2];
		u32 file_count;
		u32 tex_file_count;
		u32 meta_offset;
		u32 meta_size;
		u32 path_offset;
		u32 path_size;
		u32 type_offset;
		u32 type_size;
		u32 size_offset;
		u32 size_size;
		u32 body_offset;
		u32 body_size;
		u32 tex_path_offset;
		u32 tex_path_size;
		u32 tex_size_offset;
		u32 tex_size_size;
		u32 tex_body_offset;
		u32 tex_body_size;
	};
#pragma pack(pop)
	static_assert(sizeof(p2m_header_v1) == 64, "p2m_header_v1 struct not packed to 64 bytes");
	static_assert(sizeof(p2m_header) == 0x50, "p2m_header_v3 struct not packed to 0x50 bytes");
	
	enum ModType : u16
	{
		isoFile = 0,
		intAsset = 1,
		//pcsx2Tex = 2
	};
	struct mod_file
	{
		std::string path;
		ModType type;
		u32 size;
		u32 pos;
		bool tmp;
	};

	struct tex_file
	{
		std::string path;
		u32 size;
		u32 pos;
	};

	void parseP2Mv1(p2m_header_v1& hd_v1, p2m_header& hd);
	bool parseP2MHeader(FILE* stream, p2m_header& hd);
	mod_file GetP2MFile(FILE* stream, p2m_header& hd, int index);
	std::vector<mod_file> GetP2MFiles(FILE* stream, p2m_header& hd);
	std::vector<mod_file> GetP2MFiles(FILE* stream, std::string modpath);
	std::vector<mod_file> GetP2MFiles(std::string modpath);
	std::vector<mod_file> GetP2MFilesByModName(std::string modname);
	mod_file GetP2MFile(FILE* stream, p2m_header& hd, std::string path);
	std::vector<tex_file> GetP2MTexFiles(FILE* stream, p2m_header& hd);
	std::string GetP2MPathFromModName(std::string modname);

} // namespace P2M