#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <windows.h>

class IIconProvider;

class IconProviderRegistry
{
public:
	static IconProviderRegistry& Instance();

	void RegisterProvider(const std::wstring& name, std::unique_ptr<IIconProvider> provider);
	HBITMAP LoadMenuItemIcon(const std::wstring& iconSpec, UINT dpi, HINSTANCE module) const;

	void RegisterBuiltInProviders();

private:
	IconProviderRegistry() = default;

	HBITMAP LoadMenuItemIconUncached(const std::wstring& iconSpec, UINT dpi, HINSTANCE module) const;

	std::vector<std::wstring> m_chainOrder;
	std::unordered_map<std::wstring, std::unique_ptr<IIconProvider>> m_providers;
	mutable std::mutex m_cacheMutex;
	mutable std::unordered_map<std::wstring, HBITMAP> m_iconCache;
};