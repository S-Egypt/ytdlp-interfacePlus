#pragma once

// Command builders for exact-frame capture and section merging.
// Frame capture reads only the bytes ffmpeg needs (HTTP range seeks on the direct stream URL),
// instead of downloading the whole video first.

#include <cstdio>
#include <string>

namespace frame_capture
{
	// 123.456 s -> "00:02:03.456"
	inline std::string timestamp(double seconds)
	{
		if(seconds < 0) seconds = 0;
		const auto total_ms {static_cast<unsigned long long>(seconds * 1000.0 + 0.5)};
		const auto ms {total_ms % 1000}, total_s {total_ms / 1000};
		const auto s {total_s % 60}, m {(total_s / 60) % 60}, h {total_s / 3600};
		char buf[32];
		std::snprintf(buf, sizeof buf, "%02llu:%02llu:%02llu.%03llu", h, m, s, ms);
		return buf;
	}

	// Parses "[hour:][minute:]second" (the same format as the sections dialog). Returns -1 on bad input.
	inline double parse_seconds(const std::string &text)
	{
		if(text.empty()) return 0;
		double total {0};
		size_t start {0};
		int parts {0};
		while(true)
		{
			const auto colon {text.find(':', start)};
			const auto piece {text.substr(start, colon == std::string::npos ? std::string::npos : colon - start)};
			if(piece.empty()) return -1;
			for(char c : piece)
				if(c < '0' || c > '9') return -1;
			total = total * 60 + std::stod(piece);
			++parts;
			if(colon == std::string::npos) break;
			start = colon + 1;
		}
		return parts > 3 ? -1 : total;
	}

	// Step 1: resolve the direct stream URL for the requested height (0 = best).
	//   yt-dlp -g -f "bv*[height<=H]" <page url>
	inline std::string resolve_stream_args(const std::string &page_url, unsigned height)
	{
		std::string fmt {"bv*"};
		if(height) fmt += "[height<=" + std::to_string(height) + "]";
		return "-g -f \"" + fmt + "\" \"" + page_url + "\"";
	}

	// Step 2: grab one frame from the direct URL. -ss before -i seeks by HTTP range request.
	//   ffmpeg -ss T -i URL -frames:v 1 -q:v 2 out.jpg
	inline std::string grab_frame_args(const std::string &stream_url, double seconds, const std::string &out_path)
	{
		return "-hide_banner -loglevel error -ss " + timestamp(seconds) + " -i \"" + stream_url +
			"\" -frames:v 1 -q:v 2 -y \"" + out_path + "\"";
	}

	// Merge pieces listed in a concat file. Stream copy is fast but cuts on keyframes.
	inline std::string merge_copy_args(const std::string &list_path, const std::string &out_path)
	{
		return "-hide_banner -loglevel error -f concat -safe 0 -i \"" + list_path + "\" -c copy -y \"" + out_path + "\"";
	}

	// Merge with re-encoding: exact cut points, slower.
	inline std::string merge_reencode_args(const std::string &list_path, const std::string &out_path)
	{
		return "-hide_banner -loglevel error -f concat -safe 0 -i \"" + list_path +
			"\" -c:v libx264 -crf 18 -preset veryfast -c:a aac -b:a 192k -y \"" + out_path + "\"";
	}

	// One line of a concat list file.
	inline std::string concat_line(const std::string &file_path)
	{
		std::string escaped;
		for(char c : file_path)
		{
			if(c == '\'') escaped += "'\\''";
			else escaped += c;
		}
		return "file '" + escaped + "'";
	}
}
