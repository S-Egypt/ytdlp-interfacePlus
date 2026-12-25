#pragma once

// Inbox folder shared by the native host (writer) and the app (reader).
// Writers create "<name>.tmp" and rename to ".json" when complete, so readers never see partial files.
// Invalid entries are moved to a "rejected" folder instead of being retried forever.

#include <cstdlib>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "native_messaging.hpp"

namespace inbox_reader
{
	namespace fs = std::filesystem;

	inline fs::path default_inbox_dir()
	{
		if(const char *local = std::getenv("LOCALAPPDATA"); local && *local)
			return fs::path {local} / "ytdlp-interface" / "inbox";
		if(const char *home = std::getenv("HOME"); home && *home)
			return fs::path {home} / ".local" / "share" / "ytdlp-interface" / "inbox";
		return fs::path {"inbox"};
	}

	// Writes one request atomically. Returns the final path, or empty on failure.
	inline fs::path write_request(const fs::path &dir, const native_messaging::request &r, std::uint64_t unix_ms)
	{
		std::error_code ec;
		fs::create_directories(dir, ec);
		if(ec) return {};
		std::random_device rd;
		const auto name {native_messaging::inbox_filename(unix_ms, rd())};
		const auto tmp {dir / (name + ".tmp")}, final_path {dir / name};
		{
			std::ofstream out {tmp, std::ios::binary | std::ios::trunc};
			if(!out) return {};
			out << native_messaging::to_json(r).dump();
			if(!out) return {};
		}
		fs::rename(tmp, final_path, ec);
		if(ec)
		{
			fs::remove(tmp, ec);
			return {};
		}
		return final_path;
	}

	// Reads every complete .json entry in name order. Invalid entries move to dir/rejected.
	inline std::vector<native_messaging::request> scan(const fs::path &dir, std::vector<fs::path> *rejected = nullptr)
	{
		std::vector<native_messaging::request> out;
		std::error_code ec;
		if(!fs::is_directory(dir, ec)) return out;
		std::vector<fs::path> files;
		for(const auto &entry : fs::directory_iterator {dir, ec})
			if(entry.is_regular_file(ec) && entry.path().extension() == ".json")
				files.push_back(entry.path());
		std::sort(files.begin(), files.end());
		for(const auto &path : files)
		{
			std::string error;
			auto req {native_messaging::read_inbox_file(path, &error)};
			if(req)
			{
				out.push_back(std::move(*req));
				fs::remove(path, ec);
			}
			else
			{
				const auto rej_dir {dir / "rejected"};
				fs::create_directories(rej_dir, ec);
				const auto dest {rej_dir / path.filename()};
				fs::rename(path, dest, ec);
				if(rejected) rejected->push_back(dest);
			}
		}
		return out;
	}
}
