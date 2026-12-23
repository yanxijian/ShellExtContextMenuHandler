// Verifies ExecutorRegistry chain ordering, short-circuiting and unknown names.
// Compiles the REAL ExecutorRegistry.cpp and built-in executor sources.
#include "../src/actions/ActionPlaceholders.cpp"
#include "../src/actions/DemoActionLogExecutor.cpp"
#include "../src/actions/ExecutorRegistry.cpp"
#include "../src/actions/LaunchExecutor.cpp"
#include "../src/actions/MessageBoxExecutor.cpp"
#include "../src/menu/PathHelpers.cpp"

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
	std::vector<std::wstring> g_log;

	class RecordingExecutor : public IActionExecutor
	{
	public:
		RecordingExecutor(const std::wstring& name, bool result)
			: m_name(name)
			, m_result(result)
		{
		}

		bool CanExecute(const MenuAction&) const override
		{
			return true;
		}

		bool Execute(const MenuContext&, const MenuAction&, HWND) override
		{
			g_log.push_back(m_name);
			return m_result;
		}

	private:
		std::wstring m_name;
		bool m_result;
	};
} // namespace

int main()
{
	ExecutorRegistry& registry = ExecutorRegistry::Instance();

	printf("== E1: built-in executors are registered ==\n");
	{
		CHECK(registry.GetExecutor(L"messageBox") != nullptr);
		CHECK(registry.GetExecutor(L"launch") != nullptr);
		CHECK(registry.GetExecutor(L"demo:actionLog") != nullptr);
		CHECK(registry.GetExecutor(L"missing") == nullptr);

		// The built-in default chain logs, declines the message box for a launch
		// action, and fails on the empty command without showing any UI.
		MenuContext emptyContext;
		MenuAction launchAction;
		launchAction.type = MenuActionType::Launch;
		CHECK(!registry.ExecuteChain(emptyContext, launchAction, nullptr, {}));
	}

	registry.RegisterExecutor(L"test:first", std::unique_ptr<IActionExecutor>(new RecordingExecutor(L"first", false)));
	registry.RegisterExecutor(L"test:second", std::unique_ptr<IActionExecutor>(new RecordingExecutor(L"second", true)));
	registry.RegisterExecutor(L"test:third", std::unique_ptr<IActionExecutor>(new RecordingExecutor(L"third", true)));

	MenuContext context;
	MenuAction action;
	action.type = MenuActionType::ShowMessage;

	printf("== E2: chain runs in order and stops after the first success ==\n");
	{
		g_log.clear();
		CHECK(registry.ExecuteChain(context, action, nullptr, {L"test:first", L"test:second", L"test:third"}));
		CHECK(g_log.size() == 2);
		CHECK(g_log[0] == L"first");
		CHECK(g_log[1] == L"second");
	}

	printf("== E3: unknown names are skipped and all-false returns false ==\n");
	{
		g_log.clear();
		CHECK(registry.ExecuteChain(context, action, nullptr, {L"test:first", L"missing", L"test:second"}));
		CHECK(g_log.size() == 2);
		CHECK(g_log[0] == L"first");
		CHECK(g_log[1] == L"second");

		g_log.clear();
		CHECK(!registry.ExecuteChain(context, action, nullptr, {L"test:first", L"missing"}));
		CHECK(g_log.size() == 1);
	}

	printf("\n%d/%d checks passed\n", g_total - g_failed, g_total);
	return g_failed == 0 ? 0 : 1;
}
