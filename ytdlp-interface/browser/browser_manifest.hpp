#pragma once

// Native messaging host manifest: the JSON Chrome reads to find the host program.
// Pure string building, so it can be tested anywhere. The Windows registry part is in browser_install.hpp.

#include <string>

#include "../json.hpp"

namespace browser_manifest
{
	inline const char *host_name() { return "com.ytdlp_interface.host"; }

	// `host_path`: full path to ytdlp-interface-host.exe. `extension_id`: 32 letters a-p.
	inline std::string build(const std::string &host_path, const std::string &extension_id)
	{
		nlohmann::json j {
			{"name", host_name()},
			{"description", "ytdlp-interface download bridge"},
			{"path", host_path},
			{"type", "stdio"},
			{"allowed_origins", nlohmann::json::array({"chrome-extension://" + extension_id + "/"})},
		};
		return j.dump(2);
	}

	inline bool valid_extension_id(const std::string &id)
	{
		if(id.size() != 32) return false;
		for(char c : id)
			if(c < 'a' || c > 'p') return false;
		return true;
	}
}
