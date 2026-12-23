// Verifies SVG/BMP icon loading, DPI scaling and cache copy ownership.
// Compiles the REAL icon providers and their supporting sources.
#include "../src/icons/BitmapFileIconProvider.cpp"
#include "../src/icons/DefaultResourceIconProvider.cpp"
#include "../src/icons/IconBitmapUtils.cpp"
#include "../src/icons/IconProviderRegistry.cpp"
#include "../src/icons/SvgIconProvider.cpp"
#include "../src/menu/PathHelpers.cpp"
#include "../src/platform/DpiProvider.cpp"
#include "../src/platform/OsVersion.cpp"

#include <cstdio>
#include <string>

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

#ifndef SHELLEXT_TEST_ICON_DIR
#define SHELLEXT_TEST_ICON_DIR L"config/icons"
#endif

#ifndef SHELLEXT_TEST_BMP_PATH
#define SHELLEXT_TEST_BMP_PATH L"src/resources/OK.bmp"
#endif

static bool BitmapWidth(HBITMAP bitmap, LONG& width)
{
	if (bitmap == nullptr)
	{
		return false;
	}

	BITMAP info = {};
	if (GetObject(bitmap, sizeof(info), &info) == 0)
	{
		return false;
	}

	width = info.bmWidth;
	return true;
}

int main()
{
	IconProviderRegistry& registry = IconProviderRegistry::Instance();
	const std::wstring svgPath = std::wstring(SHELLEXT_TEST_ICON_DIR) + L"/file-F.svg";

	printf("== I1: SVG icons load and callers can delete the returned bitmap ==\n");
	{
		HBITMAP first = registry.LoadMenuItemIcon(svgPath, 96, nullptr);
		LONG firstWidth = 0;
		CHECK(BitmapWidth(first, firstWidth));
		CHECK(firstWidth > 0);
		if (first != nullptr)
		{
			DeleteObject(first);
		}

		// The second call serves a copy from the cache; deleting it must leave
		// the cached prototype intact for later calls.
		HBITMAP second = registry.LoadMenuItemIcon(svgPath, 96, nullptr);
		LONG secondWidth = 0;
		CHECK(BitmapWidth(second, secondWidth));
		CHECK(secondWidth == firstWidth);
		if (second != nullptr)
		{
			DeleteObject(second);
		}

		HBITMAP third = registry.LoadMenuItemIcon(svgPath, 96, nullptr);
		CHECK(third != nullptr);
		if (third != nullptr)
		{
			DeleteObject(third);
		}
	}

	printf("== I2: higher DPI requests scale the bitmap ==\n");
	{
		HBITMAP at96 = registry.LoadMenuItemIcon(svgPath, 96, nullptr);
		HBITMAP at192 = registry.LoadMenuItemIcon(svgPath, 192, nullptr);
		LONG width96 = 0;
		LONG width192 = 0;
		CHECK(BitmapWidth(at96, width96));
		CHECK(BitmapWidth(at192, width192));
		CHECK(width192 > width96);
		if (at96 != nullptr)
		{
			DeleteObject(at96);
		}
		if (at192 != nullptr)
		{
			DeleteObject(at192);
		}
	}

	printf("== I3: BMP icons load through the bitmap provider ==\n");
	{
		HBITMAP bitmap = registry.LoadMenuItemIcon(SHELLEXT_TEST_BMP_PATH, 96, nullptr);
		LONG width = 0;
		CHECK(BitmapWidth(bitmap, width));
		CHECK(width > 0);
		if (bitmap != nullptr)
		{
			DeleteObject(bitmap);
		}
	}

	printf("== I4: missing or empty icon specs fall back safely ==\n");
	{
		HBITMAP missing = registry.LoadMenuItemIcon(svgPath + L".missing.svg", 96, nullptr);
		CHECK(missing == nullptr);
		HBITMAP empty = registry.LoadMenuItemIcon(L"", 96, nullptr);
		CHECK(empty == nullptr);
	}

	printf("\n%d/%d checks passed\n", g_total - g_failed, g_total);
	return g_failed == 0 ? 0 : 1;
}
