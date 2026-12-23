#include "DemoHideTempItemGate.h"

#include <cwctype>

bool DemoHideTempItemGate::ShouldShow(const MenuContext& context, const MenuItemDef& item)
{
	UNREFERENCED_PARAMETER(item);

	for (const auto& selected : context.selected)
	{
		std::wstring path = selected.path;
		for (auto& ch : path)
		{
			ch = static_cast<wchar_t>(towlower(ch));
			if (ch == L'/')
			{
				ch = L'\\';
			}
		}

		if (path.find(L"\\temp\\") != std::wstring::npos)
		{
			return false;
		}

		// Also match a selected object or folder whose own name is "temp".
		const std::wstring suffix = L"\\temp";
		if (path.size() >= suffix.size() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0)
		{
			return false;
		}
	}

	return true;
}