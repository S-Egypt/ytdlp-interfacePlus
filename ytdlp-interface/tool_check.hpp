#pragma once

// Runtime detection of external tools (yt-dlp, ffmpeg, ffprobe, deno).
// These binaries are not shipped in the package; the user supplies them.
// Searches the configured folder first, then the application folder, then PATH.

#include <filesystem>
#include <string>
#include <vector>

#include <windows.h>

namespace tool_check
{
	namespace fs = std::filesystem;

	struct missing_tool
	{
		std::wstring name;      // e.g. L"ffmpeg.exe"
		fs::path expected_dir;  // folder the user should place it in
		bool required;          // false = optional feature only
	};

	inline bool file_exists(const fs::path &p)
	{
		std::error_code ec;
		return !p.empty() && fs::is_regular_file(p, ec) && !ec;
	}

	inline bool on_path(const std::wstring &exe)
	{
		wchar_t buf[MAX_PATH] {};
		DWORD n {SearchPathW(nullptr, exe.c_str(), nullptr, MAX_PATH, buf, nullptr)};
		return n > 0 && n < MAX_PATH;
	}

	// Returns true if `exe` is found in any of the candidate folders or on PATH.
	inline bool found(const std::wstring &exe, const std::vector<fs::path> &folders)
	{
		for(const auto &dir : folders)
			if(!dir.empty() && file_exists(dir / exe))
				return true;
		return on_path(exe);
	}

	// `ytdlp_dir`, `ffmpeg_dir`: folders from settings (may be empty or relative).
	// `appdir`: the folder containing ytdlp-interface.exe.
	inline std::vector<missing_tool> check(const fs::path &ytdlp_dir, const fs::path &ffmpeg_dir, const fs::path &appdir)
	{
		std::vector<missing_tool> missing;

		const std::vector<fs::path> ytdlp_search {ytdlp_dir, appdir};
		if(!found(L"yt-dlp.exe", ytdlp_search) && !found(L"yt-dlp_win7.exe", ytdlp_search) &&
			!found(L"yt-dlp_x86.exe", ytdlp_search) && !found(L"yt-dlp_x86_win7.exe", ytdlp_search))
			missing.push_back({L"yt-dlp.exe", appdir, true});

		const std::vector<fs::path> ff_search {ffmpeg_dir, appdir};
		if(!found(L"ffmpeg.exe", ff_search))
			missing.push_back({L"ffmpeg.exe", ffmpeg_dir.empty() ? appdir : ffmpeg_dir, true});
		if(!found(L"ffprobe.exe", ff_search))
			missing.push_back({L"ffprobe.exe", ffmpeg_dir.empty() ? appdir : ffmpeg_dir, true});

		const std::vector<fs::path> deno_search {appdir};
		if(!found(L"deno.exe", deno_search))
			missing.push_back({L"deno.exe", appdir, false}); // YouTube formats may be missing without it

		return missing;
	}

	// Human-readable summary for the startup dialog.
	inline std::wstring describe(const std::vector<missing_tool> &missing)
	{
		std::wstring text;
		for(const auto &m : missing)
		{
			text += L"  " + m.name + (m.required ? L"" : L"  (optional, recommended)") + L"\n";
			text += L"      expected in: " + m.expected_dir.wstring() + L"\n";
		}
		return text;
	}
}
