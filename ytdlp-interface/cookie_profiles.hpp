#pragma once

// Browser profile discovery and yt-dlp "browser:profile" argument building.
// Parsing functions take file contents as strings, so they can be tested without a browser installed.

#include <string>
#include <string_view>
#include <vector>

#include "json.hpp"

namespace cookie_profiles
{
	// Chromium-family browsers keep a "Local State" file whose profile.info_cache object
	// is keyed by profile folder name ("Default", "Profile 1", ...).
	inline std::vector<std::string> chromium_profiles(std::string_view local_state_json)
	{
		std::vector<std::string> out;
		const std::string text(local_state_json);
		const auto root = nlohmann::json::parse(text, nullptr, false);
		if(root.is_discarded() || !root.contains("profile") || !root["profile"].contains("info_cache")) return out;
		for(auto it = root["profile"]["info_cache"].begin(); it != root["profile"]["info_cache"].end(); ++it)
			out.push_back(it.key());
		return out;
	}

	// Firefox keeps profiles.ini with [ProfileN] sections holding Path=<folder name>.
	inline std::vector<std::string> firefox_profiles(std::string_view ini)
	{
		std::vector<std::string> out;
		bool in_profile {false};
		size_t pos {0};
		while(pos <= ini.size())
		{
			auto eol {ini.find('\n', pos)};
			if(eol == std::string_view::npos) eol = ini.size();
			std::string_view line {ini.substr(pos, eol - pos)};
			if(!line.empty() && line.back() == '\r') line.remove_suffix(1);
			if(line.starts_with('['))
				in_profile = line.starts_with("[Profile");
			else if(in_profile && line.starts_with("Path="))
				out.emplace_back(line.substr(5));
			pos = eol + 1;
		}
		return out;
	}

	// "chrome" + "Profile 1" -> chrome:"Profile 1" (quoted because of the space).
	// An empty profile returns the browser alone.
	inline std::wstring browser_arg(const std::wstring &browser, const std::wstring &profile)
	{
		if(profile.empty()) return browser;
		if(profile.find(L' ') != std::wstring::npos)
			return browser + L":\"" + profile + L"\"";
		return browser + L":" + profile;
	}
}
