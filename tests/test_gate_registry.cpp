// Verifies gate chain semantics and JsonFilterGate selection filtering.
// Links the REAL GateRegistry.cpp and built-in gate sources.
#include "../src/gates/GateRegistry.h"
#include "../src/gates/JsonFilterGate.h"

#include <cstdio>
#include <memory>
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

namespace
{
	class FixedExtensionGate : public IExtensionGate
	{
	public:
		explicit FixedExtensionGate(bool result)
			: m_result(result)
		{
		}

		bool ShouldActivate(const MenuContext&) override
		{
			return m_result;
		}

	private:
		bool m_result;
	};

	class FixedItemGate : public IMenuItemGate
	{
	public:
		explicit FixedItemGate(bool result)
			: m_result(result)
		{
		}

		bool ShouldShow(const MenuContext&, const MenuItemDef&) override
		{
			return m_result;
		}

	private:
		bool m_result;
	};

	class FixedPresentationGate : public IMenuItemPresentationGate
	{
	public:
		explicit FixedPresentationGate(MenuItemState state)
			: m_state(state)
		{
		}

		MenuItemState Evaluate(const MenuContext&, const MenuItemDef&) override
		{
			return m_state;
		}

	private:
		MenuItemState m_state;
	};

	MenuContext SingleFileContext(const wchar_t* path, const wchar_t* extension)
	{
		MenuContext context;
		SelectedItem item;
		item.path = path;
		item.extension = extension;
		item.isDirectory = false;
		context.selected.push_back(item);
		context.hasFiles = true;
		context.targetType = ShellTargetType::File;
		return context;
	}

	MenuContext DirectoryContext(const wchar_t* path)
	{
		MenuContext context;
		SelectedItem item;
		item.path = path;
		item.extension = L"";
		item.isDirectory = true;
		context.selected.push_back(item);
		context.hasFolders = true;
		context.targetType = ShellTargetType::Directory;
		return context;
	}

	MenuContext BackgroundContext(const wchar_t* folderPath)
	{
		MenuContext context;
		context.folderPath = folderPath;
		context.targetType = ShellTargetType::DirectoryBackground;
		return context;
	}

	MenuItemDef MakeItem()
	{
		MenuItemDef item;
		item.id = L"test-item";
		item.label = L"Test";
		item.verb = L"test";
		item.filter.minSelection = 0;
		item.filter.maxSelection = 0;
		item.filter.filesOnly = false;
		item.filter.foldersOnly = false;
		return item;
	}
} // namespace

int main()
{
	GateRegistry& registry = GateRegistry::Instance();
	registry.RegisterExtensionGate(L"test:allow", std::unique_ptr<IExtensionGate>(new FixedExtensionGate(true)));
	registry.RegisterExtensionGate(L"test:deny", std::unique_ptr<IExtensionGate>(new FixedExtensionGate(false)));
	registry.RegisterItemGate(L"test:allow", std::unique_ptr<IMenuItemGate>(new FixedItemGate(true)));
	registry.RegisterItemGate(L"test:deny", std::unique_ptr<IMenuItemGate>(new FixedItemGate(false)));
	registry.RegisterPresentationGate(L"test:hidden",
									  std::unique_ptr<IMenuItemPresentationGate>(new FixedPresentationGate(MenuItemState::Hidden)));
	registry.RegisterPresentationGate(L"test:disabled",
									  std::unique_ptr<IMenuItemPresentationGate>(new FixedPresentationGate(MenuItemState::Disabled)));
	registry.RegisterPresentationGate(L"test:enabled",
									  std::unique_ptr<IMenuItemPresentationGate>(new FixedPresentationGate(MenuItemState::Enabled)));
	registry.RegisterPresentationGate(L"prefixedGate",
									  std::unique_ptr<IMenuItemPresentationGate>(new FixedPresentationGate(MenuItemState::Disabled)));

	const MenuContext fileContext = SingleFileContext(L"C:\\dir\\a.cpp", L".cpp");
	MenuItemDef item = MakeItem();

	printf("== G1: built-in gates are registered ==\n");
	{
		CHECK(registry.GetExtensionGate(L"extensionPass") != nullptr);
		CHECK(registry.GetItemGate(L"jsonFilter") != nullptr);
		CHECK(registry.GetPresentationGate(L"presentationPass") != nullptr);
		CHECK(registry.GetItemGate(L"demo:hideTemp") != nullptr);
		CHECK(registry.GetPresentationGate(L"demo:readOnlyDisable") != nullptr);
	}

	printf("== G2: extension chain uses AND and empty chain uses the default ==\n");
	{
		CHECK(registry.EvaluateExtensionChain(fileContext, {}));
		CHECK(registry.EvaluateExtensionChain(fileContext, {L"test:allow"}));
		CHECK(!registry.EvaluateExtensionChain(fileContext, {L"test:deny"}));
		CHECK(!registry.EvaluateExtensionChain(fileContext, {L"test:allow", L"test:deny"}));
		CHECK(!registry.EvaluateExtensionChain(fileContext, {L"test:deny", L"test:allow"}));
		CHECK(registry.EvaluateExtensionChain(fileContext, {L"test:allow", L"missingGate"}));
	}

	printf("== G3: item chain uses AND and empty chain falls back to jsonFilter ==\n");
	{
		CHECK(registry.EvaluateItemChain(fileContext, item, {}));
		CHECK(registry.EvaluateItemChain(fileContext, item, {L"test:allow"}));
		CHECK(!registry.EvaluateItemChain(fileContext, item, {L"test:allow", L"test:deny"}));
		CHECK(registry.EvaluateItemChain(fileContext, item, {L"test:allow", L"missingGate"}));

		MenuItemDef needsTwo = item;
		needsTwo.filter.minSelection = 2;
		CHECK(!registry.EvaluateItemChain(fileContext, needsTwo, {}));
	}

	printf("== G4: presentation states merge Hidden over Disabled over Enabled ==\n");
	{
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {}) == MenuItemState::Enabled);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"test:disabled", L"test:enabled"}) == MenuItemState::Disabled);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"test:enabled", L"test:disabled"}) == MenuItemState::Disabled);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"test:disabled", L"test:hidden"}) == MenuItemState::Hidden);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"test:hidden", L"test:disabled"}) == MenuItemState::Hidden);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"test:disabled", L"missingGate"}) == MenuItemState::Disabled);
		CHECK(registry.EvaluatePresentationChain(fileContext, item, {L"custom:prefixedGate"}) == MenuItemState::Disabled);
	}

	printf("== J1: JsonFilterGate extension and selection count filters ==\n");
	{
		JsonFilterGate filter;

		MenuItemDef cppOnly = item;
		cppOnly.filter.extensions = {L".cpp"};
		CHECK(filter.ShouldShow(fileContext, cppOnly));

		MenuItemDef txtOnly = item;
		txtOnly.filter.extensions = {L".txt"};
		CHECK(!filter.ShouldShow(fileContext, txtOnly));

		MenuItemDef noDot = item;
		noDot.filter.extensions = {L"CPP"};
		CHECK(filter.ShouldShow(fileContext, noDot));

		MenuItemDef excluded = item;
		excluded.filter.extensions = {L".cpp"};
		excluded.filter.excludeExtensions = {L".CPP"};
		CHECK(!filter.ShouldShow(fileContext, excluded));

		MenuItemDef twoRequired = item;
		twoRequired.filter.minSelection = 2;
		CHECK(!filter.ShouldShow(fileContext, twoRequired));

		MenuContext twoFiles = fileContext;
		SelectedItem second;
		second.path = L"C:\\dir\\b.cpp";
		second.extension = L".cpp";
		twoFiles.selected.push_back(second);

		MenuItemDef maxOne = item;
		maxOne.filter.maxSelection = 1;
		CHECK(!filter.ShouldShow(twoFiles, maxOne));
		CHECK(filter.ShouldShow(twoFiles, cppOnly));

		MenuContext noExtension = SingleFileContext(L"C:\\dir\\README", L"");
		MenuItemDef anyExtension = item;
		CHECK(filter.ShouldShow(noExtension, anyExtension));
		CHECK(!filter.ShouldShow(noExtension, cppOnly));
	}

	printf("== J2: JsonFilterGate filesOnly and foldersOnly filters ==\n");
	{
		JsonFilterGate filter;
		const MenuContext directoryContext = DirectoryContext(L"C:\\dir");

		MenuItemDef filesOnly = item;
		filesOnly.filter.filesOnly = true;
		CHECK(filter.ShouldShow(fileContext, filesOnly));
		CHECK(!filter.ShouldShow(directoryContext, filesOnly));

		MenuItemDef foldersOnly = item;
		foldersOnly.filter.foldersOnly = true;
		CHECK(!filter.ShouldShow(fileContext, foldersOnly));
		CHECK(filter.ShouldShow(directoryContext, foldersOnly));

		MenuContext mixed = fileContext;
		SelectedItem folder;
		folder.path = L"C:\\dir\\sub";
		folder.isDirectory = true;
		mixed.selected.push_back(folder);
		mixed.hasFolders = true;
		CHECK(!filter.ShouldShow(mixed, filesOnly));

		MenuItemDef bothOnly = item;
		bothOnly.filter.filesOnly = true;
		bothOnly.filter.foldersOnly = true;
		CHECK(!filter.ShouldShow(mixed, bothOnly));
	}

	printf("== J3: JsonFilterGate directory background requires foldersOnly ==\n");
	{
		JsonFilterGate filter;
		const MenuContext background = BackgroundContext(L"C:\\dir");

		MenuItemDef foldersOnly = item;
		foldersOnly.filter.foldersOnly = true;
		CHECK(filter.ShouldShow(background, foldersOnly));

		MenuItemDef unrestricted = item;
		CHECK(!filter.ShouldShow(background, unrestricted));

		MenuItemDef filesOnly = item;
		filesOnly.filter.filesOnly = true;
		CHECK(!filter.ShouldShow(background, filesOnly));

		MenuContext empty;
		CHECK(!filter.ShouldShow(empty, foldersOnly));
	}

	printf("== G5: built-in demo gates ==\n");
	{
		const MenuContext tempFile = SingleFileContext(L"C:\\proj\\Temp\\a.txt", L".txt");
		CHECK(!registry.EvaluateItemChain(tempFile, item, {L"demo:hideTemp"}));
		const MenuContext tempDir = DirectoryContext(L"C:\\proj\\Temp");
		CHECK(!registry.EvaluateItemChain(tempDir, item, {L"demo:hideTemp"}));
		const MenuContext tempish = DirectoryContext(L"C:\\proj\\Tempest");
		CHECK(registry.EvaluateItemChain(tempish, item, {L"demo:hideTemp"}));
		const MenuContext slashTemp = SingleFileContext(L"C:/proj/TEMP/x.txt", L".txt");
		CHECK(!registry.EvaluateItemChain(slashTemp, item, {L"demo:hideTemp"}));
		const MenuContext normal = SingleFileContext(L"C:\\proj\\x.txt", L".txt");
		CHECK(registry.EvaluateItemChain(normal, item, {L"demo:hideTemp"}));

		MenuContext readOnly = SingleFileContext(L"C:\\proj\\ro.txt", L".txt");
		readOnly.selected[0].attributes = FILE_ATTRIBUTE_READONLY;
		CHECK(registry.EvaluatePresentationChain(readOnly, item, {L"demo:readOnlyDisable"}) == MenuItemState::Disabled);
		readOnly.selected[0].attributes = FILE_ATTRIBUTE_NORMAL;
		CHECK(registry.EvaluatePresentationChain(readOnly, item, {L"demo:readOnlyDisable"}) == MenuItemState::Enabled);
	}

	printf("\n%d/%d checks passed\n", g_total - g_failed, g_total);
	return g_failed == 0 ? 0 : 1;
}
