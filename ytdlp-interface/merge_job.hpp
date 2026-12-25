#pragma once

// Ordering and naming for merging section files after a download.
// yt-dlp names each section file "<title> - section <start> to <end>.<ext>".

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

#include "frame_capture.hpp"

namespace merge_job
{
	// "Title - section 30 to 60.mp4" -> 30 (the start second). Returns -1 when no number is found.
	inline long long section_start(const std::string &name)
	{
		const auto pos {name.rfind(" section ")};
		if(pos == std::string::npos) return -1;
		size_t i {pos + 9};
		long long v {0};
		bool any {false};
		while(i < name.size() && std::isdigit(static_cast<unsigned char>(name[i])))
		{
			v = v * 10 + (name[i] - '0');
			any = true;
			++i;
		}
		return any ? v : -1;
	}

	// Sorts by section start, numerically, so "section 10" comes after "section 9".
	template<class Path>
	inline std::vector<Path> order_pieces(std::vector<Path> pieces)
	{
		std::stable_sort(pieces.begin(), pieces.end(), [](const Path &a, const Path &b)
		{
			return section_start(a.filename().string()) < section_start(b.filename().string());
		});
		return pieces;
	}

	// "Title - section 30 to 60" -> "Title". Names without the marker are returned unchanged.
	inline std::string base_name(const std::string &stem)
	{
		const auto pos {stem.rfind(" - section ")};
		if(pos != std::string::npos) return stem.substr(0, pos);
		const auto pos2 {stem.rfind(" section ")};
		if(pos2 != std::string::npos && section_start(stem) >= 0) return stem.substr(0, pos2);
		return stem;
	}

	// Writes the concat list file content for the given pieces.
	inline std::string concat_list(const std::vector<std::filesystem::path> &pieces)
	{
		std::string out;
		for(const auto &p : pieces)
			out += frame_capture::concat_line(p.string()) + "\n";
		return out;
	}
}
