#include "IconProviderRegistry.h"

#include "BitmapFileIconProvider.h"
#include "DefaultResourceIconProvider.h"
#include "IIconProvider.h"
#include "PathHelpers.h"
#include "ShellLog.h"
#include "SvgIconProvider.h"

#include <cstdint>
#include <string>

namespace
{
	constexpr size_t kMaxCachedIcons = 64;

	struct IconFileStamp
	{
		bool exists = false;
		unsigned long long lastWriteTime = 0;
		unsigned long long fileSize = 0;
	};

	IconFileStamp GetIconFileStamp(const std::wstring& path)
	{
		WIN32_FILE_ATTRIBUTE_DATA data = {};
		if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
		{
			return IconFileStamp();
		}

		IconFileStamp stamp;
		stamp.exists = true;
		stamp.lastWriteTime = (static_cast<unsigned long long>(data.ftLastWriteTime.dwHighDateTime) << 32)
							  | static_cast<unsigned long long>(data.ftLastWriteTime.dwLowDateTime);
		stamp.fileSize = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | static_cast<unsigned long long>(data.nFileSizeLow);
		return stamp;
	}

	std::wstring MakeIconCacheKey(const std::wstring& iconSpec, UINT dpi, HINSTANCE module)
	{
		std::wstring key = iconSpec;
		key += L'|';
		key += std::to_wstring(dpi);
		key += L'|';
		key += std::to_wstring(static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(module)));

		if (!iconSpec.empty())
		{
			const std::wstring resolvedPath = ResolveModuleRelativePath(module, iconSpec);
			const IconFileStamp stamp = GetIconFileStamp(resolvedPath);
			key += L'|';
			key += stamp.exists ? L'1' : L'0';
			key += L'|';
			key += std::to_wstring(stamp.lastWriteTime);
			key += L'|';
			key += std::to_wstring(stamp.fileSize);
		}

		return key;
	}
} // namespace

IconProviderRegistry& IconProviderRegistry::Instance()
{
	static IconProviderRegistry* const registry = []()
	{
		auto* instance = new IconProviderRegistry();
		instance->RegisterBuiltInProviders();
		return instance;
	}();
	return *registry;
}

void IconProviderRegistry::RegisterProvider(const std::wstring& name, std::unique_ptr<IIconProvider> provider)
{
	if (provider == nullptr)
	{
		return;
	}

	if (m_providers.find(name) == m_providers.end())
	{
		m_chainOrder.push_back(name);
	}

	m_providers[name] = std::move(provider);
}

HBITMAP IconProviderRegistry::LoadMenuItemIcon(const std::wstring& iconSpec, UINT dpi, HINSTANCE module) const
{
	const std::wstring cacheKey = MakeIconCacheKey(iconSpec, dpi, module);

	{
		std::lock_guard<std::mutex> cacheLock(m_cacheMutex);
		const auto it = m_iconCache.find(cacheKey);
		if (it != m_iconCache.end() && it->second != nullptr)
		{
			// Callers own and delete the returned bitmap, so hand out a copy of
			// the cached prototype instead of the prototype itself.
			HBITMAP copy = static_cast<HBITMAP>(CopyImage(it->second, IMAGE_BITMAP, 0, 0, 0));
			if (copy != nullptr)
			{
				return copy;
			}
		}
	}

	HBITMAP loaded = LoadMenuItemIconUncached(iconSpec, dpi, module);
	if (loaded == nullptr)
	{
		return nullptr;
	}

	HBITMAP prototype = static_cast<HBITMAP>(CopyImage(loaded, IMAGE_BITMAP, 0, 0, 0));
	if (prototype != nullptr)
	{
		std::lock_guard<std::mutex> cacheLock(m_cacheMutex);
		if (m_iconCache.size() >= kMaxCachedIcons)
		{
			for (const auto& entry : m_iconCache)
			{
				if (entry.second != nullptr)
				{
					DeleteObject(entry.second);
				}
			}
			m_iconCache.clear();
		}

		const auto existing = m_iconCache.find(cacheKey);
		if (existing != m_iconCache.end() && existing->second != nullptr)
		{
			DeleteObject(existing->second);
		}
		m_iconCache[cacheKey] = prototype;
	}

	return loaded;
}

HBITMAP IconProviderRegistry::LoadMenuItemIconUncached(const std::wstring& iconSpec, UINT dpi, HINSTANCE module) const
{
	for (const auto& name : m_chainOrder)
	{
		const auto it = m_providers.find(name);
		if (it == m_providers.end() || it->second == nullptr)
		{
			continue;
		}

		IIconProvider* provider = it->second.get();
		if (!provider->CanProvide(iconSpec))
		{
			continue;
		}

		HBITMAP bitmap = provider->LoadIcon(iconSpec, dpi, module);
		if (bitmap != nullptr)
		{
			return bitmap;
		}

		ShellLog(L"Icon provider '%s' failed for icon spec.", name.c_str());
	}

	DefaultResourceIconProvider fallbackProvider;
	return fallbackProvider.LoadIcon(L"", dpi, module);
}

void IconProviderRegistry::RegisterBuiltInProviders()
{
	RegisterProvider(L"svg", std::unique_ptr<IIconProvider>(new SvgIconProvider()));
	RegisterProvider(L"bmp", std::unique_ptr<IIconProvider>(new BitmapFileIconProvider()));
	RegisterProvider(L"default", std::unique_ptr<IIconProvider>(new DefaultResourceIconProvider()));
}