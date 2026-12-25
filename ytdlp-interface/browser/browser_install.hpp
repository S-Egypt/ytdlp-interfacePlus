#pragma once

// Windows registration for Chrome and Edge native messaging.
// Writes the manifest next to the host exe and points HKCU at it. Per-user, no admin rights needed.

#include <filesystem>
#include <fstream>
#include <string>

#include <windows.h>

#include "browser_manifest.hpp"

namespace browser_install
{
	namespace fs = std::filesystem;

	inline bool set_registry_default(const std::wstring &key_path, const std::wstring &value)
	{
		HKEY key {nullptr};
		if(RegCreateKeyExW(HKEY_CURRENT_USER, key_path.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS)
			return false;
		const auto bytes {static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))};
		const auto rc {RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE *>(value.c_str()), bytes)};
		RegCloseKey(key);
		return rc == ERROR_SUCCESS;
	}

	// Writes manifest + registry entries for Chrome and Edge. Returns a message for the user.
	inline std::wstring install(const fs::path &app_dir, const std::string &extension_id)
	{
		if(!browser_manifest::valid_extension_id(extension_id))
			return L"The extension ID is not valid.";
		const auto host {app_dir / L"ytdlp-interface-host.exe"};
		if(!fs::exists(host))
			return L"ytdlp-interface-host.exe was not found next to the application.";
		const auto manifest {app_dir / L"com.ytdlp_interface.host.json"};
		{
			std::ofstream out {manifest, std::ios::binary | std::ios::trunc};
			if(!out) return L"Could not write the native host manifest.";
			out << browser_manifest::build(host.string(), extension_id);
		}
		const std::wstring name {L"com.ytdlp_interface.host"};
		const bool chrome {set_registry_default(L"Software\\Google\\Chrome\\NativeMessagingHosts\\" + name, manifest.wstring())};
		const bool edge {set_registry_default(L"Software\\Microsoft\\Edge\\NativeMessagingHosts\\" + name, manifest.wstring())};
		if(!chrome && !edge) return L"Could not write the registry entries.";
		return std::wstring {L"Browser link installed for"} + (chrome ? L" Chrome" : L"") + (edge ? L" Edge" : L"") +
			L". Restart the browser, then load the extension.";
	}
}
