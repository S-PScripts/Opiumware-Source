std::string decodeb64(const std::string &Input)
{
	BIO *B64 = CALL(&BIO_new, BIO_f_base64());
	if (!B64)
		return {};

	BIO *Mem = CALL(&BIO_new_mem_buf, Input.data(), Input.size());
	if (!Mem)
	{
		CALL(&BIO_free_all, B64);
		return {};
	}

	CALL(&BIO_push, B64, Mem);
	CALL(&BIO_set_flags, B64, BIO_FLAGS_BASE64_NO_NL);

	std::vector<char> Buffer(4096);
	std::string Output;
	int Length = 0;
	while ((Length = CALL(&BIO_read, B64, Buffer.data(), static_cast<int>(Buffer.size()))) > 0)
		Output.append(Buffer.data(), static_cast<size_t>(Length));
	CALL(&BIO_free_all, B64);
	if (Length < 0)
		return {};

	return Output;
}

inline bool IsECBMode(const std::string &Mode)
{
	return Mode == OBF("ECB");
}

inline bool IsGCMMode(const std::string &Mode)
{
	return Mode == OBF("GCM");
}

inline size_t GetExpectedIVLength(const std::string &Mode)
{
	if (IsECBMode(Mode))
		return 0;
	if (IsGCMMode(Mode))
		return 12;
	return 16;
}

inline std::string NormalizeIVLength(const std::string &DecodedIv, size_t IvLength)
{
	if (DecodedIv.size() == IvLength)
		return DecodedIv;

	std::string Normalized(IvLength, '\0');
	if (DecodedIv.empty())
		return Normalized;

	for (size_t i = 0; i < IvLength; ++i)
		Normalized[i] = DecodedIv[i % DecodedIv.size()];

	return Normalized;
}

inline void ValidateAES256Key(lua_State *L, const std::string &Key, const char *Context)
{
	if (Key.size() != 32)
		luaL_error(L, OBF("%s expected a 32-byte AES key (base64-decoded)"), Context);
}

std::string EncryptAES(lua_State *L, const std::string &Data, const std::string &Key, std::string &OutIV, const std::string &Mode)
{
	const EVP_CIPHER *Cipher = nullptr;

	if (Mode == OBF("CBC"))
		Cipher = CALL(&EVP_aes_256_cbc);
	else if (Mode == OBF("CFB"))
		Cipher = CALL(&EVP_aes_256_cfb);
	else if (Mode == OBF("OFB"))
		Cipher = CALL(&EVP_aes_256_ofb);
	else if (Mode == OBF("CTR"))
		Cipher = CALL(&EVP_aes_256_ctr);
	else if (Mode == OBF("ECB"))
		Cipher = CALL(&EVP_aes_256_ecb);
	else if (Mode == OBF("GCM"))
		Cipher = CALL(&EVP_aes_256_gcm);
	else
		luaL_error(L, "%s", OBF("Unsupported AES mode"));

	ValidateAES256Key(L, Key, OBF("crypt.encrypt"));

	const bool IsGCM = IsGCMMode(Mode);
	const size_t IVLength = GetExpectedIVLength(Mode);
	const bool NeedsIV = IVLength != 0;
	std::vector<unsigned char> Iv(IVLength);
	if (NeedsIV && OutIV.empty())
	{
		if (CALL(&RAND_bytes, Iv.data(), static_cast<int>(IVLength)) != 1)
			luaL_error(L, "%s", OBF("failed to generate IV"));
		OutIV.assign(reinterpret_cast<const char *>(Iv.data()), IVLength);
	}
	else if (NeedsIV)
	{
		auto DecodedIV = decodeb64(OutIV);
		DecodedIV = NormalizeIVLength(DecodedIV, IVLength);
		CALL(&memcpy, Iv.data(), DecodedIV.data(), IVLength);
		OutIV = DecodedIV;
	}
	else
		OutIV.clear();

	EVP_CIPHER_CTX *Ctx = CALL(&EVP_CIPHER_CTX_new);
	if (!Ctx)
		luaL_error(L, "%s", OBF("failed to create cipher context"));

	std::vector<unsigned char> Ciphertext(Data.size() + EVP_MAX_BLOCK_LENGTH);
	int Len = 0, FinalLen = 0;

	const unsigned char *IVPtr = NeedsIV ? Iv.data() : nullptr;
	if (IsGCM)
	{
		if (CALL(&EVP_EncryptInit_ex, Ctx, Cipher, nullptr, nullptr, nullptr) != 1 ||
			CALL(&EVP_CIPHER_CTX_ctrl, Ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(IVLength), nullptr) != 1 ||
			CALL(&EVP_EncryptInit_ex, Ctx, nullptr, nullptr, (const unsigned char *)Key.data(), IVPtr) != 1)
		{
			CALL(&EVP_CIPHER_CTX_free, Ctx);
			luaL_error(L, "%s", OBF("failed to initialize encryption"));
		}
	}
	else if (CALL(&EVP_EncryptInit_ex, Ctx, Cipher, nullptr, (const unsigned char *)Key.data(), IVPtr) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed to initialize encryption"));
	}

	if (CALL(&EVP_EncryptUpdate, Ctx, Ciphertext.data(), &Len, (const unsigned char *)Data.data(), (int)Data.size()) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed during encryption"));
	}

	if (CALL(&EVP_EncryptFinal_ex, Ctx, Ciphertext.data() + Len, &FinalLen) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed to finalize encryption"));
	}

	if (IsGCM)
	{
		unsigned char Tag[16];
		if (CALL(&EVP_CIPHER_CTX_ctrl, Ctx, EVP_CTRL_GCM_GET_TAG, sizeof(Tag), Tag) != 1)
		{
			CALL(&EVP_CIPHER_CTX_free, Ctx);
			luaL_error(L, "%s", OBF("failed to get GCM authentication tag"));
		}
		Ciphertext.insert(Ciphertext.end(), Tag, Tag + sizeof(Tag));
	}

	CALL(&EVP_CIPHER_CTX_free, Ctx);

	Ciphertext.resize(Len + FinalLen);
	return std::string(Ciphertext.begin(), Ciphertext.end());
}

std::string DecryptAES(lua_State *L, const std::string &Data, const std::string &Key, const std::string &IVBase64, const std::string &Mode)
{
	const EVP_CIPHER *Cipher = nullptr;

	if (Mode == OBF("CBC"))
		Cipher = CALL(&EVP_aes_256_cbc);
	else if (Mode == OBF("CFB"))
		Cipher = CALL(&EVP_aes_256_cfb);
	else if (Mode == OBF("OFB"))
		Cipher = CALL(&EVP_aes_256_ofb);
	else if (Mode == OBF("CTR"))
		Cipher = CALL(&EVP_aes_256_ctr);
	else if (Mode == OBF("ECB"))
		Cipher = CALL(&EVP_aes_256_ecb);
	else if (Mode == OBF("GCM"))
		Cipher = CALL(&EVP_aes_256_gcm);
	else
		luaL_error(L, "%s", OBF("Unsupported AES mode"));

	ValidateAES256Key(L, Key, OBF("crypt.decrypt"));
	const bool IsGCM = IsGCMMode(Mode);
	const size_t IVLength = GetExpectedIVLength(Mode);
	const bool NeedsIV = IVLength != 0;

	std::string IV;
	const unsigned char *IVPtr = nullptr;
	if (NeedsIV)
	{
		IV = decodeb64(IVBase64);
		IV = NormalizeIVLength(IV, IVLength);
		IVPtr = (const unsigned char *)IV.data();
	}

	EVP_CIPHER_CTX *Ctx = CALL(&EVP_CIPHER_CTX_new);
	if (!Ctx)
		luaL_error(L, "%s", OBF("failed to create cipher context"));

	const unsigned char *CipherInput = reinterpret_cast<const unsigned char *>(Data.data());
	size_t CipherInputLen = Data.size();
	unsigned char Tag[16];
	if (IsGCM)
	{
		if (Data.size() < sizeof(Tag))
		{
			CALL(&EVP_CIPHER_CTX_free, Ctx);
			luaL_error(L, "%s", OBF("ciphertext is too short for GCM authentication tag"));
		}

		CipherInputLen -= sizeof(Tag);
		CALL(&memcpy, Tag, Data.data() + CipherInputLen, sizeof(Tag));
	}

	std::vector<unsigned char> Plaintext(CipherInputLen + EVP_MAX_BLOCK_LENGTH);
	int Len = 0, FinalLen = 0;

	if (IsGCM)
	{
		if (CALL(&EVP_DecryptInit_ex, Ctx, Cipher, nullptr, nullptr, nullptr) != 1 ||
			CALL(&EVP_CIPHER_CTX_ctrl, Ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(IVLength), nullptr) != 1 ||
			CALL(&EVP_DecryptInit_ex, Ctx, nullptr, nullptr, (const unsigned char *)Key.data(), IVPtr) != 1)
		{
			CALL(&EVP_CIPHER_CTX_free, Ctx);
			luaL_error(L, "%s", OBF("failed to initialize decryption"));
		}
	}
	else if (CALL(&EVP_DecryptInit_ex, Ctx, Cipher, nullptr, (const unsigned char *)Key.data(), IVPtr) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed to initialize decryption"));
	}

	if (CALL(&EVP_DecryptUpdate, Ctx, Plaintext.data(), &Len, CipherInput, static_cast<int>(CipherInputLen)) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed during decryption"));
	}

	if (IsGCM)
	{
		if (CALL(&EVP_CIPHER_CTX_ctrl, Ctx, EVP_CTRL_GCM_SET_TAG, sizeof(Tag), Tag) != 1)
		{
			CALL(&EVP_CIPHER_CTX_free, Ctx);
			luaL_error(L, "%s", OBF("failed to set GCM authentication tag"));
		}
	}

	if (CALL(&EVP_DecryptFinal_ex, Ctx, Plaintext.data() + Len, &FinalLen) != 1)
	{
		CALL(&EVP_CIPHER_CTX_free, Ctx);
		luaL_error(L, "%s", OBF("failed to finalize decryption (invalid key/iv/ciphertext)"));
	}

	CALL(&EVP_CIPHER_CTX_free, Ctx);

	Plaintext.resize(Len + FinalLen);
	return std::string(Plaintext.begin(), Plaintext.end());
}

std::string ConvertHex(const unsigned char *Data, size_t Length)
{
	std::ostringstream Oss;
	for (size_t i = 0; i < Length; ++i)
		Oss << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << (int)Data[i];
	return Oss.str();
}

namespace Crypt
{
	int base64encode(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		size_t Len;
		const char *Input = lua_tolstring(L, 1, &Len);
		std::string Encoded = encodeb64(std::string(Input, Len));
		lua_pushlstring(L, Encoded.c_str(), Encoded.size());
		return 1;
	}

	int base64decode(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		size_t Len;
		const char *Input = lua_tolstring(L, 1, &Len);
		std::string Decoded = decodeb64(std::string(Input, Len));
		lua_pushlstring(L, Decoded.c_str(), Decoded.size());
		return 1;
	}

	int generatebytes(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		int ByteCount = lua_tointeger(L, 1);
		if (ByteCount <= 0)
			luaL_error(L, "%s", OBF("crypt.generatebytes expects a positive number"));

		std::vector<unsigned char> Buffer(ByteCount);
		if (CALL(&RAND_bytes, Buffer.data(), ByteCount) != 1)
			luaL_error(L, "%s", OBF("crypt.generatebytes failed to generate secure bytes"));

		std::string Encoded = encodeb64(std::string(reinterpret_cast<char *>(Buffer.data()), ByteCount));
		lua_pushlstring(L, Encoded.c_str(), Encoded.size());
		return 1;
	}

	int generatekey(lua_State *L)
	{
		unsigned char Key[32];
		CALL(&RAND_bytes, Key, sizeof(Key));
		std::string EncodedKey = encodeb64(std::string((char *)Key, 32));
		lua_pushlstring(L, EncodedKey.c_str(), EncodedKey.size());
		return 1;
	}

	int encrypt(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		size_t Len;
		std::string Data = lua_tolstring(L, 1, &Len);
		std::string KeyBase64 = lua_tostring(L, 2);
		std::string IVBase64 = luaL_optlstring(L, 3, "", nullptr);
		std::string Mode = luaL_optlstring(L, 4, OBF("CBC"), nullptr);

		std::string Key = decodeb64(KeyBase64);
		std::string OutIV = IVBase64;
		std::string Encrypted = EncryptAES(L, Data, Key, OutIV, Mode);
		std::string EncryptedBase64 = encodeb64(Encrypted);
		std::string IVOutBase64 = encodeb64(OutIV);

		lua_pushlstring(L, EncryptedBase64.c_str(), EncryptedBase64.size());
		lua_pushlstring(L, IVOutBase64.c_str(), IVOutBase64.size());
		return 2;
	}

	int decrypt(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 3), 3, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 4), 4, OBF("string"));

		std::string EncryptedBase64 = lua_tostring(L, 1);
		std::string KeyBase64 = lua_tostring(L, 2);
		std::string IVBase64 = lua_tostring(L, 3);
		std::string Mode = lua_tostring(L, 4);

		std::string Encrypted = decodeb64(EncryptedBase64);
		std::string Key = decodeb64(KeyBase64);
		std::string Decrypted = DecryptAES(L, Encrypted, Key, IVBase64, Mode);

		lua_pushlstring(L, Decrypted.c_str(), Decrypted.size());
		return 1;
	}

	int random(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));

		int ByteCount = lua_tointeger(L, 1);
		if (ByteCount <= 0)
			luaL_error(L, "%s", OBF("crypt.random expects a positive number"));

		int RawLen = (ByteCount * 3) / 4 + 3;

		std::vector<unsigned char> Buffer(RawLen);

		if (CALL(&RAND_bytes, Buffer.data(), RawLen) != 1)
			luaL_error(L, "%s", OBF("crypt.random failed to generate secure bytes"));

		std::string Encoded = encodeb64(std::string(reinterpret_cast<char *>(Buffer.data()), RawLen));

		if (Encoded.size() > static_cast<size_t>(ByteCount))
			Encoded.resize(ByteCount);

		lua_pushlstring(L, Encoded.c_str(), Encoded.size());
		return 1;
	}

	int hmac(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 3), 3, OBF("string"));

		size_t KeyLen;
		const char *Key = lua_tolstring(L, 1, &KeyLen);
		size_t DataLen;
		const char *Data = lua_tolstring(L, 2, &DataLen);
		const char *Algorithm = lua_tostring(L, 3);

		const EVP_MD *md = EVP_get_digestbyname(Algorithm);
		if (!md)
			luaL_error(L, OBF("crypt.hmac does not support this algorithm: %s"), Algorithm);

		unsigned char Result[EVP_MAX_MD_SIZE];
		unsigned int ResultLen = 0;

		CALL(&HMAC, md, Key, static_cast<int>(KeyLen), reinterpret_cast<const unsigned char *>(Data), DataLen, Result, &ResultLen);
		std::string Encoded = encodeb64(std::string(reinterpret_cast<char *>(Result), ResultLen));
		lua_pushlstring(L, Encoded.c_str(), Encoded.size());
		return 1;
	}

	int hash(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		size_t DataLen;
		const char *Data = lua_tolstring(L, 1, &DataLen);
		const char *Algorithm = lua_tostring(L, 2);

		const EVP_MD *md = CALL(&EVP_get_digestbyname, Algorithm);
		if (!md)
			luaL_error(L, OBF("crypt.hash does not support this algorithm: %s"), Algorithm);

		EVP_MD_CTX *Ctx = CALL(&EVP_MD_CTX_new);
		unsigned char Hash[EVP_MAX_MD_SIZE];
		unsigned int HashLength = 0;

		CALL(&EVP_DigestInit_ex, Ctx, md, nullptr);
		CALL(&EVP_DigestUpdate, Ctx, Data, DataLen);
		CALL(&EVP_DigestFinal_ex, Ctx, Hash, &HashLength);
		CALL(&EVP_MD_CTX_free, Ctx);

		std::string Hex = ConvertHex(Hash, HashLength);
		lua_pushlstring(L, Hex.c_str(), Hex.size());
		return 1;
	}
}
