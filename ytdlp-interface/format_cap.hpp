#pragma once

// Bitrate-based format helpers.
//
// tbr is yt-dlp's total bitrate in kbps. A video format's tbr may include audio
// (muxed formats), so audio is added conservatively for video-only formats only.

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <map>
#include <string>

#include "json.hpp"

namespace format_cap
{
	using nlohmann::json;

	inline bool is_number(const json &j, const char *key)
	{
		return j.contains(key) && j[key].is_number();
	}

	inline bool has_codec(const json &f, const char *key)
	{
		return f.contains(key) && f[key].is_string() && f[key].get_ref<const std::string &>() != "none";
	}

	// Returns the height to fall back to, or 0 when no change is needed.
	// Rule: take the default (highest) height. If its estimated total bitrate
	// exceeds max_tbr_kbps, return the next lower available height.
	inline int fallback_height(const json &formats, double max_tbr_kbps)
	{
		if(max_tbr_kbps <= 0 || !formats.is_array()) return 0;

		std::map<int, double> video_tbr; // height -> highest tbr seen at that height
		double audio_tbr {0};
		for(const auto &f : formats)
		{
			if(!f.is_object() || !is_number(f, "tbr")) continue;
			const double tbr {f["tbr"].get<double>()};
			const bool has_v {has_codec(f, "vcodec")}, has_a {has_codec(f, "acodec")};
			if(has_v && is_number(f, "height"))
			{
				const int h {f["height"].get<int>()};
				if(h > 0) video_tbr[h] = std::max(video_tbr[h], tbr);
			}
			else if(!has_v && has_a)
				audio_tbr = std::max(audio_tbr, tbr);
		}
		if(video_tbr.size() < 2) return 0;

		const auto top {std::prev(video_tbr.end())};
		const double total {top->second + audio_tbr};
		if(total <= max_tbr_kbps) return 0;

		// The next lower available resolution.
		return std::prev(top)->first;
	}

	// Format selector for the fallback height. Keeps the default audio choice.
	inline std::string selector_for_height(int height)
	{
		const auto h {std::to_string(height)};
		return "bv*[height<=" + h + "]+ba/b[height<=" + h + "]";
	}

	// Live estimate for a section length, from a known total bitrate in kbps.
	inline std::uint64_t estimate_bytes_for_seconds(double tbr_kbps, double seconds)
	{
		if(tbr_kbps <= 0 || seconds <= 0) return 0;
		return static_cast<std::uint64_t>(tbr_kbps * 125.0 * seconds); // kbps -> bytes/s = kbps*1000/8
	}

	// Size estimate in bytes. Uses exact or approximate size if yt-dlp provides it,
	// otherwise tbr * duration. Returns 0 when nothing is known.
	inline std::uint64_t estimate_bytes(const json &format, double duration_seconds)
	{
		if(format.is_object())
		{
			if(is_number(format, "filesize")) return format["filesize"].get<std::uint64_t>();
			if(is_number(format, "filesize_approx")) return format["filesize_approx"].get<std::uint64_t>();
		}
		if(duration_seconds > 0 && format.is_object() && is_number(format, "tbr"))
			return estimate_bytes_for_seconds(format["tbr"].get<double>(), duration_seconds);
		return 0;
	}

	// Estimated download size for the default selection: best video (highest height,
	// then highest tbr) plus best separate audio. Returns 0 when nothing is known.
	inline std::uint64_t estimate_download_bytes(const json &formats, double duration_seconds)
	{
		if(!formats.is_array()) return 0;
		const json *best_v {nullptr}, *best_a {nullptr};
		for(const auto &f : formats)
		{
			if(!f.is_object()) continue;
			const bool has_v {has_codec(f, "vcodec")}, has_a {has_codec(f, "acodec")};
			if(has_v && is_number(f, "height"))
			{
				if(!best_v)
					best_v = &f;
				else
				{
					const auto hf {f["height"].get<int>()}, hb {(*best_v)["height"].get<int>()};
					const double tf {is_number(f, "tbr") ? f["tbr"].get<double>() : 0.0};
					const double tb {is_number(*best_v, "tbr") ? (*best_v)["tbr"].get<double>() : 0.0};
					if(hf > hb || (hf == hb && tf > tb)) best_v = &f;
				}
			}
			else if(!has_v && has_a && is_number(f, "tbr"))
			{
				if(!best_a || f["tbr"].get<double>() > (*best_a)["tbr"].get<double>())
					best_a = &f;
			}
		}
		std::uint64_t total {0};
		if(best_v) total += estimate_bytes(*best_v, duration_seconds);
		if(best_a) total += estimate_bytes(*best_a, duration_seconds);
		return total;
	}

	// Total bitrate (kbps) of the default selection: best video tbr plus best audio tbr.
	// Used for live section estimates. Returns 0 when unknown.
	inline double total_tbr(const json &formats)
	{
		if(!formats.is_array()) return 0;
		double best_v {0}, best_a {0};
		for(const auto &f : formats)
		{
			if(!f.is_object() || !is_number(f, "tbr")) continue;
			const double tbr {f["tbr"].get<double>()};
			const bool has_v {has_codec(f, "vcodec")}, has_a {has_codec(f, "acodec")};
			if(has_v) best_v = std::max(best_v, tbr);
			else if(has_a) best_a = std::max(best_a, tbr);
		}
		return best_v + best_a;
	}
}
