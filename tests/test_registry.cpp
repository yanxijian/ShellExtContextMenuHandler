// Verifies registry registration transactions against a disposable HKCU subtree:
// rollback on partial failure, legacy target cleanup, and idempotent removal.
// Compiles the REAL Reg.cpp and ShellTarget.cpp.
#include "../src/registry/Reg.cpp"

#include <cstdio>
#include <string>
#include <vector>

void ShellLog(PCWSTR, ...)
{
}

static int g_failed = 0;
static int g_total = 0;

#define CHECK(cond)                                                                                                                        \
	do                                                                                                                                     \
	{                                                                                                                                      \
		++g_total;                                                                                                                         \
		if (!(cond))                                                                                                                       \
		{                                                                                                                                  \
			++g_failed;                                                                                                                    \
			printf("  FAIL(line %d): %s\n", __LINE__, #cond);                                                                              \
		}                                                                                                                                  \
	} while (0)

static const CLSID kTestClsid = {0x11111111, 0x2222, 0x3333, {0x44, 0x44, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55}};

static std::wstring RootPath(const wchar_t* name)
{
	return std::wstring(L"Software\\ShellExtContextMenuHandlerTests\\") + std::to_wstring(GetCurrentProcessId()) + L"\\" + name;
}

static bool CreateTestRoot(const wchar_t* name, HKEY& rootKey, std::wstring& path)
{
	path = RootPath(name);
	HKEY key = nullptr;
	const LONG result =
		RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &key, nullptr);
	if (result != ERROR_SUCCESS)
	{
		return false;
	}

	rootKey = key;
	return true;
}

static void DestroyTestRoot(HKEY rootKey, const std::wstring& path)
{
	if (rootKey != nullptr)
	{
		RegCloseKey(rootKey);
	}
	RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
}

static bool KeyExists(HKEY rootKey, const std::wstring& subkey)
{
	HKEY key = nullptr;
	if (RegOpenKeyExW(rootKey, subkey.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS)
	{
		return false;
	}

	RegCloseKey(key);
	return true;
}

static std::wstring ReadValue(HKEY rootKey, const std::wstring& subkey, PCWSTR valueName)
{
	HKEY key = nullptr;
	if (RegOpenKeyExW(rootKey, subkey.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS)
	{
		return std::wstring();
	}

	wchar_t buffer[1024] = {};
	DWORD size = sizeof(buffer);
	DWORD type = 0;
	const LONG result = RegQueryValueExW(key, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size);
	RegCloseKey(key);

	if (result != ERROR_SUCCESS || type != REG_SZ)
	{
		return std::wstring();
	}

	return std::wstring(buffer);
}

static std::wstring ClsidString()
{
	wchar_t buffer[64] = {};
	StringFromGUID2(kTestClsid, buffer, ARRAYSIZE(buffer));
	return std::wstring(buffer);
}

static std::wstring HandlerKey(const wchar_t* fileType)
{
	return std::wstring(fileType) + L"\\shellex\\ContextMenuHandlers\\" + ClsidString();
}

int main()
{
	const std::wstring clsid = ClsidString();

	printf("== R1: successful registration writes COM and Shell keys ==\n");
	{
		HKEY root = nullptr;
		std::wstring path;
		CHECK(CreateTestRoot(L"success", root, path));
		const std::vector<ShellTargetType> registrations = {ShellTargetType::File, ShellTargetType::Directory};
		CHECK(RegisterShellExtension(root, L"C:\\fake\\test.dll", kTestClsid, L"Friendly Class", L"Friendly Menu", registrations) == S_OK);

		const std::wstring inproc = L"CLSID\\" + clsid + L"\\InprocServer32";
		CHECK(ReadValue(root, inproc, nullptr) == L"C:\\fake\\test.dll");
		CHECK(ReadValue(root, inproc, L"ThreadingModel") == L"Apartment");
		CHECK(ReadValue(root, L"CLSID\\" + clsid, nullptr) == L"Friendly Class");
		CHECK(ReadValue(root, HandlerKey(L"*"), nullptr) == L"Friendly Menu");
		CHECK(KeyExists(root, HandlerKey(L"Directory")));
		CHECK(!KeyExists(root, HandlerKey(L"Drive")));
		DestroyTestRoot(root, path);
	}

	printf("== R2: known targets not configured are removed as legacy cleanup ==\n");
	{
		HKEY root = nullptr;
		std::wstring path;
		CHECK(CreateTestRoot(L"legacy", root, path));
		const std::vector<ShellTargetType> allTargets = {ShellTargetType::File, ShellTargetType::Directory,
														 ShellTargetType::DirectoryBackground, ShellTargetType::Drive,
														 ShellTargetType::FileSystemObject};
		CHECK(RegisterShellExtension(root, L"C:\\fake\\test.dll", kTestClsid, L"Friendly Class", L"Friendly Menu", allTargets) == S_OK);
		CHECK(KeyExists(root, HandlerKey(L"Drive")));
		CHECK(KeyExists(root, HandlerKey(L"AllFilesystemObjects")));

		const std::vector<ShellTargetType> reduced = {ShellTargetType::File};
		CHECK(RegisterShellExtension(root, L"C:\\fake\\test.dll", kTestClsid, L"Friendly Class", L"Friendly Menu", reduced) == S_OK);
		CHECK(KeyExists(root, HandlerKey(L"*")));
		CHECK(!KeyExists(root, HandlerKey(L"Directory")));
		CHECK(!KeyExists(root, HandlerKey(L"Directory\\Background")));
		CHECK(!KeyExists(root, HandlerKey(L"Drive")));
		CHECK(!KeyExists(root, HandlerKey(L"AllFilesystemObjects")));
		CHECK(KeyExists(root, L"CLSID\\" + clsid));
		DestroyTestRoot(root, path);
	}

	printf("== R3: failure on a later target removes every target and the CLSID ==\n");
	{
		HKEY root = nullptr;
		std::wstring path;
		CHECK(CreateTestRoot(L"rollback", root, path));
		const std::vector<ShellTargetType> registrations = {ShellTargetType::File, ShellTargetType::Directory,
															static_cast<ShellTargetType>(99)};
		CHECK(FAILED(RegisterShellExtension(root, L"C:\\fake\\test.dll", kTestClsid, L"Friendly Class", L"Friendly Menu", registrations)));
		CHECK(!KeyExists(root, HandlerKey(L"*")));
		CHECK(!KeyExists(root, HandlerKey(L"Directory")));
		CHECK(!KeyExists(root, L"CLSID\\" + clsid));
		DestroyTestRoot(root, path);
	}

	printf("== R4: unregister is idempotent and removes all known targets ==\n");
	{
		HKEY root = nullptr;
		std::wstring path;
		CHECK(CreateTestRoot(L"unregister", root, path));
		const std::vector<ShellTargetType> registrations = {ShellTargetType::File, ShellTargetType::Drive};
		CHECK(RegisterShellExtension(root, L"C:\\fake\\test.dll", kTestClsid, L"Friendly Class", L"Friendly Menu", registrations) == S_OK);
		CHECK(RegisterShellExtContextMenuHandler(root, L"Directory", kTestClsid, L"Stale Handler") == S_OK);
		CHECK(UnregisterShellExtension(root, kTestClsid) == S_OK);
		CHECK(!KeyExists(root, HandlerKey(L"*")));
		CHECK(!KeyExists(root, HandlerKey(L"Directory")));
		CHECK(!KeyExists(root, HandlerKey(L"Drive")));
		CHECK(!KeyExists(root, L"CLSID\\" + clsid));
		CHECK(UnregisterShellExtension(root, kTestClsid) == S_OK);
		DestroyTestRoot(root, path);
	}

	printf("\n%d/%d checks passed\n", g_total - g_failed, g_total);
	return g_failed == 0 ? 0 : 1;
}
