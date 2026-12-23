/****************************** Module Header ******************************\
Module Name:  Reg.cpp
Project:      CppShellExtContextMenuHandler
Copyright (c) Microsoft Corporation.

The file implements the reusable helper functions to register and unregister
in-process COM components and shell context menu handlers in the registry.

RegisterInprocServer - register the in-process component in the registry.
UnregisterInprocServer - unregister the in-process component in the registry.
RegisterShellExtContextMenuHandler - register the context menu handler.
UnregisterShellExtContextMenuHandler - unregister the context menu handler.

This source is subject to the Microsoft Public License.
See http://www.microsoft.com/opensource/licenses.mspx#Ms-PL.
All other rights reserved.

THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF ANY KIND,
EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A PARTICULAR PURPOSE.
\***************************************************************************/

#include "Reg.h"

#include "ShellLog.h"

#include <algorithm>
#include <strsafe.h>

namespace
{
	const ShellTargetType kKnownTargets[] = {ShellTargetType::File, ShellTargetType::Directory, ShellTargetType::DirectoryBackground,
											 ShellTargetType::Drive, ShellTargetType::FileSystemObject};

	HRESULT DeleteRegistryTree(HKEY rootKey, PCWSTR subKey)
	{
		const LONG result = RegDeleteTree(rootKey, subKey);
		if (result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND)
		{
			return S_OK;
		}

		return HRESULT_FROM_WIN32(result);
	}

	HRESULT SetRegistryKeyAndValue(HKEY rootKey, PCWSTR subKey, PCWSTR valueName, PCWSTR data)
	{
		HKEY hKey = NULL;
		const LONG openResult = RegCreateKeyEx(rootKey, subKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &hKey, NULL);
		if (openResult != ERROR_SUCCESS)
		{
			return HRESULT_FROM_WIN32(openResult);
		}

		HRESULT hr = S_OK;
		if (data != NULL)
		{
			// Per RegSetValueEx documentation, REG_SZ data includes the terminating null.
			const DWORD cbData = (lstrlen(data) + 1) * sizeof(*data);
			hr = HRESULT_FROM_WIN32(RegSetValueEx(hKey, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(data), cbData));
		}

		RegCloseKey(hKey);
		return hr;
	}

	bool KeyExists(HKEY rootKey, PCWSTR subKey)
	{
		HKEY hKey = NULL;
		if (RegOpenKeyEx(rootKey, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
		{
			return false;
		}

		RegCloseKey(hKey);
		return true;
	}

	void SetFirstFailure(HRESULT current, HRESULT& firstFailure)
	{
		if (FAILED(current) && SUCCEEDED(firstFailure))
		{
			firstFailure = current;
		}
	}

	HRESULT UnregisterTarget(HKEY rootKey, ShellTargetType targetType, const CLSID& clsid)
	{
		const PCWSTR fileType = GetShellTargetRegistryFileType(targetType);
		return fileType == nullptr ? E_INVALIDARG : UnregisterShellExtContextMenuHandler(rootKey, fileType, clsid);
	}
} // namespace

HRESULT RegisterInprocServer(HKEY rootKey, PCWSTR pszModule, const CLSID& clsid, PCWSTR pszFriendlyName, PCWSTR pszThreadModel)
{
	if (rootKey == NULL || pszModule == NULL || pszThreadModel == NULL)
	{
		return E_INVALIDARG;
	}

	wchar_t szCLSID[MAX_PATH];
	StringFromGUID2(clsid, szCLSID, ARRAYSIZE(szCLSID));

	wchar_t szClsidSubkey[MAX_PATH];
	HRESULT hr = StringCchPrintf(szClsidSubkey, ARRAYSIZE(szClsidSubkey), L"CLSID\\%s", szCLSID);
	if (FAILED(hr))
	{
		return hr;
	}

	const bool existedBefore = KeyExists(rootKey, szClsidSubkey);

	hr = SetRegistryKeyAndValue(rootKey, szClsidSubkey, NULL, pszFriendlyName);
	if (SUCCEEDED(hr))
	{
		wchar_t szInprocSubkey[MAX_PATH];
		hr = StringCchPrintf(szInprocSubkey, ARRAYSIZE(szInprocSubkey), L"CLSID\\%s\\InprocServer32", szCLSID);
		if (SUCCEEDED(hr))
		{
			hr = SetRegistryKeyAndValue(rootKey, szInprocSubkey, NULL, pszModule);
			if (SUCCEEDED(hr))
			{
				hr = SetRegistryKeyAndValue(rootKey, szInprocSubkey, L"ThreadingModel", pszThreadModel);
			}
		}
	}

	if (FAILED(hr) && !existedBefore)
	{
		// Remove a partially created CLSID key, but never delete a pre-existing
		// component registration that existed before this call.
		DeleteRegistryTree(rootKey, szClsidSubkey);
	}

	return hr;
}

HRESULT UnregisterInprocServer(HKEY rootKey, const CLSID& clsid)
{
	if (rootKey == NULL)
	{
		return E_INVALIDARG;
	}

	wchar_t szCLSID[MAX_PATH];
	StringFromGUID2(clsid, szCLSID, ARRAYSIZE(szCLSID));

	wchar_t szSubkey[MAX_PATH];
	const HRESULT hr = StringCchPrintf(szSubkey, ARRAYSIZE(szSubkey), L"CLSID\\%s", szCLSID);
	if (FAILED(hr))
	{
		return hr;
	}

	return DeleteRegistryTree(rootKey, szSubkey);
}

HRESULT RegisterShellExtContextMenuHandler(HKEY rootKey, PCWSTR pszFileType, const CLSID& clsid, PCWSTR pszFriendlyName)
{
	if (rootKey == NULL || pszFileType == NULL)
	{
		return E_INVALIDARG;
	}

	wchar_t szCLSID[MAX_PATH];
	StringFromGUID2(clsid, szCLSID, ARRAYSIZE(szCLSID));

	wchar_t szSubkey[MAX_PATH];
	const HRESULT hr = StringCchPrintf(szSubkey, ARRAYSIZE(szSubkey), L"%s\\shellex\\ContextMenuHandlers\\%s", pszFileType, szCLSID);
	if (FAILED(hr))
	{
		return hr;
	}

	return SetRegistryKeyAndValue(rootKey, szSubkey, NULL, pszFriendlyName);
}

HRESULT UnregisterShellExtContextMenuHandler(HKEY rootKey, PCWSTR pszFileType, const CLSID& clsid)
{
	if (rootKey == NULL || pszFileType == NULL)
	{
		return E_INVALIDARG;
	}

	wchar_t szCLSID[MAX_PATH];
	StringFromGUID2(clsid, szCLSID, ARRAYSIZE(szCLSID));

	wchar_t szSubkey[MAX_PATH];
	const HRESULT hr = StringCchPrintf(szSubkey, ARRAYSIZE(szSubkey), L"%s\\shellex\\ContextMenuHandlers\\%s", pszFileType, szCLSID);
	if (FAILED(hr))
	{
		return hr;
	}

	return DeleteRegistryTree(rootKey, szSubkey);
}

HRESULT RegisterShellExtension(HKEY rootKey, PCWSTR modulePath, const CLSID& clsid, PCWSTR friendlyClassName, PCWSTR friendlyMenuName,
							   const std::vector<ShellTargetType>& registrations)
{
	if (rootKey == NULL || modulePath == NULL)
	{
		return E_INVALIDARG;
	}

	std::vector<ShellTargetType> registeredTargets;
	bool inprocRegistered = false;

	try
	{
		HRESULT hr = RegisterInprocServer(rootKey, modulePath, clsid, friendlyClassName, L"Apartment");
		if (FAILED(hr))
		{
			return hr;
		}
		inprocRegistered = true;

		for (const ShellTargetType targetType : registrations)
		{
			// Track before writing so an exception between a successful call and
			// the next loop iteration still gets cleaned up by the catch handler.
			registeredTargets.push_back(targetType);
			const PCWSTR fileType = GetShellTargetRegistryFileType(targetType);
			hr = fileType == nullptr ? E_INVALIDARG : RegisterShellExtContextMenuHandler(rootKey, fileType, clsid, friendlyMenuName);
			if (FAILED(hr))
			{
				for (const ShellTargetType registeredTarget : registeredTargets)
				{
					UnregisterTarget(rootKey, registeredTarget, clsid);
				}
				UnregisterInprocServer(rootKey, clsid);
				return hr;
			}
		}

		for (const ShellTargetType knownTarget : kKnownTargets)
		{
			if (std::find(registrations.begin(), registrations.end(), knownTarget) == registrations.end())
			{
				const HRESULT cleanupHr = UnregisterTarget(rootKey, knownTarget, clsid);
				if (FAILED(cleanupHr))
				{
					ShellLog(L"Failed to remove legacy shell registration target; "
							 L"keeping the current registration: %08X",
							 cleanupHr);
				}
			}
		}

		return S_OK;
	}
	catch (...)
	{
		for (const ShellTargetType registeredTarget : registeredTargets)
		{
			UnregisterTarget(rootKey, registeredTarget, clsid);
		}
		if (inprocRegistered)
		{
			UnregisterInprocServer(rootKey, clsid);
		}
		OutputDebugStringW(L"[ShellExt] Unhandled exception in RegisterShellExtension\n");
		return E_FAIL;
	}
}

HRESULT UnregisterShellExtension(HKEY rootKey, const CLSID& clsid)
{
	if (rootKey == NULL)
	{
		return E_INVALIDARG;
	}

	HRESULT firstFailure = S_OK;
	for (const ShellTargetType targetType : kKnownTargets)
	{
		SetFirstFailure(UnregisterTarget(rootKey, targetType, clsid), firstFailure);
	}

	SetFirstFailure(UnregisterInprocServer(rootKey, clsid), firstFailure);
	return firstFailure;
}
