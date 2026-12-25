#pragma once

// Storyboard lookup: maps a timestamp to the sprite sheet fragment and tile that shows it.
//
// yt-dlp exposes a storyboard as a format with "rows", "columns", per-tile "width"/"height",
// and "fragments" (one sprite sheet each, with its "duration"). Each sheet holds rows*columns
// tiles that split the fragment duration evenly, in row-major order.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace storyboard
{
	struct fragment {
		std::string url;
		double duration {0};
	};

	struct sheet {
		unsigned rows {0}, columns {0};
		unsigned tile_width {0}, tile_height {0};
		std::vector<fragment> fragments;
	};

	struct location {
		size_t fragment_index {0};
		unsigned tile_index {0};       // row-major within the sheet
		unsigned x {0}, y {0};         // pixel offset of the tile inside the sheet
		unsigned width {0}, height {0};
		double tile_start {0};         // seconds from the start of the video
	};

	inline std::optional<sheet> from_format(const nlohmann::json &f)
	{
		if(!f.is_object() || !f.contains("fragments") || !f["fragments"].is_array()) return std::nullopt;
		sheet s;
		if(f.contains("rows") && f["rows"].is_number_unsigned()) s.rows = f["rows"].get<unsigned>();
		if(f.contains("columns") && f["columns"].is_number_unsigned()) s.columns = f["columns"].get<unsigned>();
		if(f.contains("width") && f["width"].is_number_unsigned()) s.tile_width = f["width"].get<unsigned>();
		if(f.contains("height") && f["height"].is_number_unsigned()) s.tile_height = f["height"].get<unsigned>();
		if(!s.rows || !s.columns) return std::nullopt;
		for(const auto &frag : f["fragments"])
		{
			if(!frag.is_object() || !frag.contains("url") || !frag["url"].is_string()) continue;
			fragment fr;
			fr.url = frag["url"].get<std::string>();
			if(frag.contains("duration") && frag["duration"].is_number()) fr.duration = frag["duration"].get<double>();
			s.fragments.push_back(std::move(fr));
		}
		if(s.fragments.empty()) return std::nullopt;
		return s;
	}

	// Returns the tile that covers `seconds`, or nullopt if the time is outside the storyboard.
	inline std::optional<location> locate(const sheet &s, double seconds)
	{
		if(seconds < 0) return std::nullopt;
		const unsigned tiles = s.rows * s.columns;
		double start {0};
		for(size_t i {0}; i < s.fragments.size(); ++i)
		{
			const auto &fr {s.fragments[i]};
			if(fr.duration <= 0) continue;
			if(seconds < start + fr.duration)
			{
				const double per_tile {fr.duration / tiles};
				auto idx {static_cast<unsigned>((seconds - start) / per_tile)};
				if(idx >= tiles) idx = tiles - 1;
				location loc;
				loc.fragment_index = i;
				loc.tile_index = idx;
				loc.x = (idx % s.columns) * s.tile_width;
				loc.y = (idx / s.columns) * s.tile_height;
				loc.width = s.tile_width;
				loc.height = s.tile_height;
				loc.tile_start = start + idx * per_tile;
				return loc;
			}
			start += fr.duration;
		}
		return std::nullopt;
	}

	// Chooses the storyboard format with the largest tiles from a yt-dlp format list.
	// A storyboard is a format whose format_note is "storyboard" or whose format_id starts with "sb".
	inline std::optional<sheet> pick_from_formats(const nlohmann::json &formats)
	{
		if(!formats.is_array()) return std::nullopt;
		std::optional<sheet> best;
		for(const auto &f : formats)
		{
			if(!f.is_object()) continue;
			const bool note_match {f.contains("format_note") && f["format_note"].is_string() && f["format_note"].get<std::string>() == "storyboard"};
			const bool id_match {f.contains("format_id") && f["format_id"].is_string() && f["format_id"].get<std::string>().starts_with("sb")};
			if(!note_match && !id_match) continue;
			auto s {from_format(f)};
			if(!s) continue;
			if(!best || s->tile_width > best->tile_width) best = std::move(s);
		}
		return best;
	}
}
