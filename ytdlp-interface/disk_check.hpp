#pragma once

// Free-space check before starting a job. Fails open: if the space cannot be
// determined, the job is allowed to start.

#include <cstdint>
#include <filesystem>
#include <windows.h>

namespace disk_check
{
	namespace fs = std::filesystem;

	inline bool free_bytes(const fs::path &folder, std::uint64_t &out)
	{
		ULARGE_INTEGER avail {};
		if(!GetDiskFreeSpaceExW(folder.wstring().c_str(), &avail, nullptr, nullptr)) return false;
		out = avail.QuadPart;
		return true;
	}

	// Needs the estimate plus 10% plus a 256 MiB reserve.
	inline std::uint64_t required_bytes(std::uint64_t estimate)
	{
		return estimate ? estimate + estimate / 10 + (256ull << 20) : 0;
	}

	inline bool has_room(const fs::path &folder, std::uint64_t estimate, std::uint64_t &free_out)
	{
		if(estimate == 0) return true;
		if(!free_bytes(folder, free_out)) return true;
		return free_out >= required_bytes(estimate);
	}
}
