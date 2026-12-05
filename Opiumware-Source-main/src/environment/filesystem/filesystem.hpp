std::filesystem::path SanitizePath(const std::string &Path)
{
	const std::filesystem::path Workspace = WorkspacePath;
	std::string Sanitized = Path;
	if (!Sanitized.empty() && (Sanitized[0] == '/' || Sanitized[0] == '\\'))
	{
		return std::filesystem::path();
	}
	if (Sanitized.size() >= 2 && std::isalpha(static_cast<unsigned char>(Sanitized[0])) && Sanitized[1] == ':')
	{
		return std::filesystem::path();
	}
	for (char &Ch : Sanitized)
	{
		if (Ch == '\\')
			Ch = '/';
	}
	const std::filesystem::path FullPath = Workspace / Sanitized;
	const std::filesystem::path CanonicalPath = std::filesystem::weakly_canonical(FullPath);

	if (CanonicalPath.string().compare(0, Workspace.string().size(), Workspace.string()) != 0)
	{
		return std::filesystem::path();
	}

	return CanonicalPath;
}

namespace FileSystem
{
	int readfile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		std::string Path = lua_tostring(L, 1);
		const std::filesystem::path FullPath = SanitizePath(Path);
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::ifstream File(FullPath, std::ios::binary);
		if (!File)
			luaL_error(L, "%s", OBF("file does not exist"));
		std::string Content((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
		File.close();
		lua_pushlstring(L, Content.c_str(), Content.size());
		return 1;
	}

	int writefile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		const std::filesystem::path FilePath = SanitizePath(lua_tostring(L, 1));
		size_t Len;
		const char *Data = lua_tolstring(L, 2, &Len);

		if (FilePath.empty())
			luaL_error(L, "%s", OBF("invalid path"));

		std::string Extension = FilePath.extension().string();
		std::transform(Extension.begin(), Extension.end(), Extension.begin(), ::tolower);
		if (DangerousExtensions.count(Extension))
			luaL_error(L, OBF("blocked dangerous file extension: %s"), Extension.c_str());

		std::filesystem::path DirectoryPath = FilePath.parent_path();
		if (!std::filesystem::exists(DirectoryPath))
		{
			std::error_code ErrorCode;
			if (!std::filesystem::create_directories(DirectoryPath, ErrorCode))
				luaL_error(L, OBF("failed to create directory: %s"), ErrorCode.message().c_str());
		}

		std::ofstream FileStream(FilePath, std::ios::out | std::ios::binary);
		if (!FileStream.is_open())
			luaL_error(L, "%s", OBF("failed to open file for writing"));

		FileStream.write(Data, Len);
		return 0;
	}

	int appendfile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		std::string Path = lua_tostring(L, 1);
		std::string Data = lua_tostring(L, 2);
		const std::filesystem::path FullPath = SanitizePath(Path);
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::ofstream File(FullPath, std::ios::binary | std::ios::app);
		File.write(Data.data(), Data.size());
		return 0;
	}

	int listfiles(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		std::string Path = lua_tostring(L, 1);
		std::filesystem::path Dir = SanitizePath(Path);
		if (Dir.empty())
			luaL_error(L, "%s", OBF("invalid path"));

		if (!std::filesystem::is_directory(Dir))
			luaL_error(L, "%s", OBF("path does not exist"));

		lua_newtable(L);
		int Index = 1;
		for (const auto &Entry : std::filesystem::directory_iterator(Dir))
		{
			std::string RelPath = std::filesystem::relative(Entry.path(), WorkspacePath).string();
			lua_pushlstring(L, RelPath.c_str(), RelPath.size());
			lua_rawseti(L, -2, Index++);
		}
		return 1;
	}

	int makefolder(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		const std::filesystem::path FullPath = SanitizePath(lua_tostring(L, 1));
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::filesystem::create_directories(FullPath);
		return 0;
	}

	int delfile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		const std::filesystem::path FullPath = SanitizePath(lua_tostring(L, 1));
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::filesystem::remove(FullPath);
		return 0;
	}

	int delfolder(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		const std::filesystem::path FullPath = SanitizePath(lua_tostring(L, 1));
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::filesystem::remove_all(FullPath);
		return 0;
	}

	int isfile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		const std::filesystem::path FullPath = SanitizePath(lua_tostring(L, 1));
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		bool Result = std::filesystem::is_regular_file(FullPath);
		lua_pushboolean(L, Result);
		return 1;
	}

	int isfolder(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		const std::filesystem::path FullPath = SanitizePath(lua_tostring(L, 1));
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		bool Result = std::filesystem::is_directory(FullPath);
		lua_pushboolean(L, Result);
		return 1;
	}

	int loadfile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		std::string Path = lua_tostring(L, 1);
		std::string ChunkName = luaL_optlstring(L, 2, Identifier.c_str(), nullptr);

		std::filesystem::path FullPath = SanitizePath(Path);
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::ifstream File(FullPath, std::ios::binary);
		if (!File)
			luaL_error(L, "%s", OBF("file does not exist"));
		std::string Content((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
		File.close();
		if (!Execution::Load(L, Content, ChunkName))
		{
			lua_pushnil(L);
			lua_insert(L, -2);
			return 2;
		}

		return 1;
	}

	int dofile(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		std::string Path = lua_tostring(L, 1);
		std::string ChunkName = luaL_optlstring(L, 2, Identifier.c_str(), nullptr);
		const int ArgCount = lua_gettop(L);

		std::filesystem::path FullPath = SanitizePath(Path);
		if (FullPath.empty())
			luaL_error(L, "%s", OBF("invalid path"));
		std::ifstream File(FullPath, std::ios::binary);
		if (!File)
			luaL_error(L, "%s", OBF("file does not exist"));
		std::string Content((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
		File.close();

		if (!Execution::Load(L, Content, ChunkName))
		{
			lua_pushnil(L);
			lua_insert(L, -2);
			return 2;
		}

		int Status = lua_pcall(L, 0, LUA_MULTRET, 0);
		if (Status != LUA_OK)
			luaL_error(L, "%s", OBF("failed to run file"));
		return lua_gettop(L) - ArgCount;
	}
}
