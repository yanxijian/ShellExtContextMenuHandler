// Verifies IContextMenu::InvokeCommand dispatch by Unicode verb, ANSI verb,
// and command offset (including the null MAKEINTRESOURCE(0) spelling).
// Compiles the REAL FileContextMenuExt.cpp with stubbed MenuProvider and icon/DPI dependencies.
#include "../src/extension/FileContextMenuExt.cpp"
#include "../src/icons/IIconProvider.h"

#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

HINSTANCE g_hInst = nullptr;
long g_cDllRef = 0;

void ShellLog(PCWSTR, ...)
{
}

namespace
{
	struct StubMenuState
	{
		std::vector<InsertedMenuItem> items;
		std::wstring lastExecutedId;
		HWND lastHwnd = nullptr;
		int executeCount = 0;
	};

	StubMenuState g_stub;
} // namespace

MenuProvider::MenuProvider(HINSTANCE moduleInstance)
	: m_moduleInstance(moduleInstance)
	, m_configLoaded(false)
	, m_initialized(false)
{
}

HRESULT MenuProvider::Initialize(LPCITEMIDLIST, LPDATAOBJECT, HKEY)
{
	return E_FAIL;
}

void MenuProvider::BuildInsertedItems(std::vector<InsertedMenuItem>& insertedItems)
{
	insertedItems = g_stub.items;
}

bool MenuProvider::TryGetInsertedItemByCommandOffset(UINT commandOffset, const InsertedMenuItem** item) const
{
	if (commandOffset >= g_stub.items.size())
	{
		return false;
	}

	*item = &g_stub.items[commandOffset];
	return true;
}

bool MenuProvider::TryGetInsertedItemByVerb(PCWSTR verb, const InsertedMenuItem** item) const
{
	if (verb == nullptr)
	{
		return false;
	}

	for (const auto& inserted : g_stub.items)
	{
		if (_wcsicmp(inserted.item.verb.c_str(), verb) == 0 || _wcsicmp(inserted.item.canonicalName.c_str(), verb) == 0)
		{
			*item = &inserted;
			return true;
		}
	}

	return false;
}

void MenuProvider::ExecuteItem(const InsertedMenuItem& item, HWND hwnd) const
{
	g_stub.lastExecutedId = item.item.id;
	g_stub.lastHwnd = hwnd;
	++g_stub.executeCount;
}

IconProviderRegistry& IconProviderRegistry::Instance()
{
	static IconProviderRegistry* instance = new IconProviderRegistry();
	return *instance;
}

HBITMAP IconProviderRegistry::LoadMenuItemIcon(const std::wstring&, UINT, HINSTANCE) const
{
	return nullptr;
}

namespace DpiProvider
{
	UINT GetDpiAtCursor()
	{
		return kDefaultDpi;
	}
} // namespace DpiProvider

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

static void ResetStub()
{
	g_stub = StubMenuState();

	InsertedMenuItem first;
	first.item.id = L"item-one";
	first.item.label = L"First Item";
	first.item.verb = L"demofile";
	first.item.canonicalName = L"DemoFile";
	first.item.action.type = MenuActionType::ShowMessage;
	first.state = MenuItemState::Enabled;

	InsertedMenuItem second;
	second.item.id = L"item-two";
	second.item.label = L"Second Item";
	second.item.verb = L"secondverb";
	second.item.canonicalName = L"SecondVerb";
	second.item.action.type = MenuActionType::ShowMessage;
	second.state = MenuItemState::Enabled;

	g_stub.items.push_back(first);
	g_stub.items.push_back(second);
}

int main()
{
	printf("== I1: Unicode verb matches canonicalName case-insensitively ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		wchar_t verb[] = L"demofile";
		CMINVOKECOMMANDINFOEX info = {};
		info.cbSize = sizeof(info);
		info.fMask = CMIC_MASK_UNICODE;
		info.hwnd = reinterpret_cast<HWND>(static_cast<INT_PTR>(0x1234));
		info.lpVerbW = verb;

		CHECK(extension->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info)) == S_OK);
		CHECK(g_stub.executeCount == 1);
		CHECK(g_stub.lastExecutedId == L"item-one");
		CHECK(g_stub.lastHwnd == reinterpret_cast<HWND>(static_cast<INT_PTR>(0x1234)));
		extension->Release();
	}

	printf("== I2: ANSI verb dispatches to the configured item ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		char verb[] = "SecondVerb";
		CMINVOKECOMMANDINFO info = {};
		info.cbSize = sizeof(info);
		info.lpVerb = verb;

		CHECK(extension->InvokeCommand(&info) == S_OK);
		CHECK(g_stub.executeCount == 1);
		CHECK(g_stub.lastExecutedId == L"item-two");
		extension->Release();
	}

	printf("== I3: Unicode command offset zero (null lpVerbW) dispatches ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		CMINVOKECOMMANDINFOEX info = {};
		info.cbSize = sizeof(info);
		info.fMask = CMIC_MASK_UNICODE;
		info.lpVerbW = MAKEINTRESOURCEW(0);

		CHECK(extension->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info)) == S_OK);
		CHECK(g_stub.executeCount == 1);
		CHECK(g_stub.lastExecutedId == L"item-one");
		extension->Release();
	}

	printf("== I4: ANSI command offset one dispatches ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		CMINVOKECOMMANDINFO info = {};
		info.cbSize = sizeof(info);
		info.lpVerb = MAKEINTRESOURCEA(1);

		CHECK(extension->InvokeCommand(&info) == S_OK);
		CHECK(g_stub.executeCount == 1);
		CHECK(g_stub.lastExecutedId == L"item-two");
		extension->Release();
	}

	printf("== I5: unknown verb and out-of-range offset fail without executing ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		wchar_t unknownVerb[] = L"nosuchverb";
		CMINVOKECOMMANDINFOEX unknown = {};
		unknown.cbSize = sizeof(unknown);
		unknown.fMask = CMIC_MASK_UNICODE;
		unknown.lpVerbW = unknownVerb;
		CHECK(extension->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&unknown)) == E_FAIL);

		CMINVOKECOMMANDINFOEX badOffset = {};
		badOffset.cbSize = sizeof(badOffset);
		badOffset.fMask = CMIC_MASK_UNICODE;
		badOffset.lpVerbW = MAKEINTRESOURCEW(5);
		CHECK(extension->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&badOffset)) == E_FAIL);

		CHECK(extension->InvokeCommand(nullptr) == E_INVALIDARG);
		CHECK(g_stub.executeCount == 0);
		extension->Release();
	}

	printf("== Q1: QueryContextMenu inserts labels, ids, separator and disabled state ==\n");
	{
		ResetStub();
		g_stub.items[0].item.separatorAfter = true;
		g_stub.items[1].state = MenuItemState::Disabled;
		FileContextMenuExt* extension = new FileContextMenuExt();

		HMENU menu = CreatePopupMenu();
		CHECK(menu != nullptr);
		const HRESULT hr = extension->QueryContextMenu(menu, 0, 100, 200, 0);
		CHECK(SUCCEEDED(hr));
		CHECK(HRESULT_CODE(hr) == 2);
		CHECK(GetMenuItemCount(menu) == 3);
		CHECK(GetMenuItemID(menu, 0) == 100);
		MENUITEMINFOW middleItem = {sizeof(middleItem)};
		middleItem.fMask = MIIM_FTYPE;
		CHECK(GetMenuItemInfoW(menu, 1, TRUE, &middleItem) != 0);
		CHECK((middleItem.fType & MFT_SEPARATOR) != 0);
		CHECK(GetMenuItemID(menu, 2) == 101);

		wchar_t text[64] = {};
		CHECK(GetMenuStringW(menu, 100, text, ARRAYSIZE(text), MF_BYCOMMAND) > 0);
		CHECK(std::wstring(text) == L"First Item");
		CHECK(GetMenuStringW(menu, 101, text, ARRAYSIZE(text), MF_BYCOMMAND) > 0);
		CHECK(std::wstring(text) == L"Second Item");
		CHECK((GetMenuState(menu, 100, MF_BYCOMMAND) & MF_DISABLED) == 0);
		CHECK((GetMenuState(menu, 101, MF_BYCOMMAND) & MF_DISABLED) != 0);

		DestroyMenu(menu);
		extension->Release();
	}

	printf("== Q2: QueryContextMenu honors CMF_DEFAULTONLY and the idCmdLast cap ==\n");
	{
		ResetStub();
		FileContextMenuExt* extension = new FileContextMenuExt();

		HMENU defaultOnly = CreatePopupMenu();
		CHECK(defaultOnly != nullptr);
		const HRESULT defaultOnlyHr = extension->QueryContextMenu(defaultOnly, 0, 100, 200, CMF_DEFAULTONLY);
		CHECK(SUCCEEDED(defaultOnlyHr) && HRESULT_CODE(defaultOnlyHr) == 0);
		CHECK(GetMenuItemCount(defaultOnly) == 0);
		DestroyMenu(defaultOnly);

		HMENU capped = CreatePopupMenu();
		CHECK(capped != nullptr);
		const HRESULT cappedHr = extension->QueryContextMenu(capped, 0, 100, 100, 0);
		CHECK(SUCCEEDED(cappedHr) && HRESULT_CODE(cappedHr) == 1);
		CHECK(GetMenuItemCount(capped) == 1);
		CHECK(GetMenuItemID(capped, 0) == 100);
		DestroyMenu(capped);

		extension->Release();
	}

	printf("\n%d/%d checks passed\n", g_total - g_failed, g_total);
	return g_failed == 0 ? 0 : 1;
}
