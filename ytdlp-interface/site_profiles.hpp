#pragma once

// Maps a URL's host to a preset name. The longest matching rule wins.
// A rule "youtube.com" matches "youtube.com" and "www.youtube.com", not "notyoutube.com".

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace site_profiles
{
	using rule_list = std::vector<std::pair<std::string, std::string>>; // host rule -> preset name

	inline std::string lower(std::string s)
	{
		for(auto &c : s)
			if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
		return s;
	}

	inline std::string host_of(std::string_view url)
	{
		const auto scheme {url.find("://")};
		auto rest {scheme == std::string_view::npos ? url : url.substr(scheme + 3)};
		const auto end {rest.find_first_of("/?#")};
		std::string host {rest.substr(0, end)};
		const auto at {host.rfind('@')};
		if(at != std::string::npos) host.erase(0, at + 1);
		const auto colon {host.find(':')};
		if(colon != std::string::npos) host.erase(colon);
		return lower(host);
	}

	inline std::string match(std::string_view url, const rule_list &rules)
	{
		const auto host {host_of(url)};
		std::string best;
		size_t best_len {0};
		for(const auto &[rule_host, preset] : rules)
		{
			const auto rule {lower(rule_host)};
			if(rule.empty()) continue;
			const bool exact {host == rule};
			const bool subdomain {host.size() > rule.size() && host.ends_with("." + rule)};
			if((exact || subdomain) && rule.size() > best_len)
			{
				best = preset;
				best_len = rule.size();
			}
		}
		return best;
	}
}
