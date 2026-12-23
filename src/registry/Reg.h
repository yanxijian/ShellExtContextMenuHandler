/****************************** Module Header ******************************\
Module Name:  Reg.h
Project:      CppShellExtContextMenuHandler
Copyright (c) Microsoft Corporation.

The file declares reusable helper functions to register and unregister
in-process COM components and shell context menu handlers in the registry.

RegisterInprocServer - register the in-process component in the registry.
UnregisterInprocServer - unregister the in-process component in the registry.
RegisterShellExtContextMenuHandler - register the context menu handler.
UnregisterShellExtContextMenuHandler - unregister the context menu handler.

Every helper takes the root key explicitly so production code can use
HKEY_CLASSES_ROOT while tests run against a disposable HKCU subtree.

This source is subject to the Microsoft Public License.
See http://www.microsoft.com/opensource/licenses.mspx#Ms-PL.
All other rights reserved.

THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF ANY KIND,
EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A PARTICULAR PURPOSE.
\***************************************************************************/
#pragma once
#include "ShellTarget.h"

#include <windows.h>
#include <vector>

//
//   FUNCTION: RegisterInprocServer
//
//   PURPOSE: Register the in-process component in the registry.
//
//   PARAMETERS:
//   * rootKey - Root key such as HKEY_CLASSES_ROOT or a test HKCU key
//   * pszModule - Path of the module that contains the component
//   * clsid - Class ID of the component
//   * pszFriendlyName - Friendly name
//   * pszThreadModel - Threading model
//
HRESULT RegisterInprocServer(HKEY rootKey, PCWSTR pszModule, const CLSID& clsid, PCWSTR pszFriendlyName, PCWSTR pszThreadModel);

//
//   FUNCTION: UnregisterInprocServer
//
//   PURPOSE: Unregister the in-process component in the registry.
//
//   PARAMETERS:
//   * rootKey - Root key such as HKEY_CLASSES_ROOT or a test HKCU key
//   * clsid - Class ID of the component
//
HRESULT UnregisterInprocServer(HKEY rootKey, const CLSID& clsid);

//
//   FUNCTION: RegisterShellExtContextMenuHandler
//
//   PURPOSE: Register the context menu handler under a Shell file type such
//   as '*', 'Directory', or 'Directory\Background'.
//
//   PARAMETERS:
//   * rootKey - Root key such as HKEY_CLASSES_ROOT or a test HKCU key
//   * pszFileType - The Shell file type key. The parameter must not be NULL.
//   * clsid - Class ID of the component
//   * pszFriendlyName - Friendly name
//
HRESULT RegisterShellExtContextMenuHandler(HKEY rootKey, PCWSTR pszFileType, const CLSID& clsid, PCWSTR pszFriendlyName);

//
//   FUNCTION: UnregisterShellExtContextMenuHandler
//
//   PURPOSE: Remove this project's {CLSID} key under the file type's
//   shellex\ContextMenuHandlers key.
//
//   PARAMETERS:
//   * rootKey - Root key such as HKEY_CLASSES_ROOT or a test HKCU key
//   * pszFileType - The Shell file type key. The parameter must not be NULL.
//   * clsid - Class ID of the component
//
HRESULT UnregisterShellExtContextMenuHandler(HKEY rootKey, PCWSTR pszFileType, const CLSID& clsid);

//
//   FUNCTION: RegisterShellExtension
//
//   PURPOSE: Register the inproc server and every configured Shell target.
//   If any target fails, remove every target registered in this run and the
//   inproc server entry (all-or-nothing cleanup, not a restore of prior
//   state). Known targets that are not configured are removed as legacy
//   cleanup after a successful registration.
//
HRESULT RegisterShellExtension(HKEY rootKey, PCWSTR modulePath, const CLSID& clsid, PCWSTR friendlyClassName, PCWSTR friendlyMenuName,
							   const std::vector<ShellTargetType>& registrations);

//
//   FUNCTION: UnregisterShellExtension
//
//   PURPOSE: Remove all known Shell targets and this project's CLSID key.
//   Missing keys count as success. Returns the first failure, if any.
//
HRESULT UnregisterShellExtension(HKEY rootKey, const CLSID& clsid);
