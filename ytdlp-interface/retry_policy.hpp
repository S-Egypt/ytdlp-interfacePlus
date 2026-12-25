#pragma once

// Decides whether a failed yt-dlp run should be retried, and how long to wait.
// Pure logic, no Win32 dependencies, so it can be unit-tested anywhere.

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace retry_policy
{
	inline std::string lower(std::string_view s)
	{
		std::string out {s};
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return out;
	}

	// Errors that will not change on a retry: no point waiting.
	inline bool is_permanent(std::string_view tail)
	{
		static constexpr std::string_view markers[] {
			"private video", "video unavailable", "members-only", "members only", "age-restricted",
			"sign in to confirm", "not available in your country", "copyright", "has been removed",
			"this video has been removed", "unsupported url", "no video formats found", "is not a valid url",
		};
		const auto low {lower(tail)};
		for(auto m : markers)
			if(low.find(m) != std::string::npos) return true;
		return false;
	}

	// Errors that usually go away on their own: network, throttling, server errors.
	inline bool is_transient(std::string_view tail)
	{
		static constexpr std::string_view markers[] {
			"http error 429", "http error 500", "http error 502", "http error 503", "http error 504",
			"timed out", "timeout", "connection reset", "connection refused", "temporary failure",
			"network is unreachable", "remote end closed", "incomplete data received", "unable to download",
			"unable to connect", "tlsv1", "ssl", "name or service not known", "temporarily unavailable",
		};
		const auto low {lower(tail)};
		for(auto m : markers)
			if(low.find(m) != std::string::npos) return true;
		return false;
	}

	// `attempt` is 1 for the first run. `max_retries` is how many retries are allowed after it.
	// `working` is false when the user pressed stop; never retry then.
	inline bool should_retry(unsigned attempt, unsigned max_retries, std::string_view tail, bool working)
	{
		if(!working || attempt == 0 || attempt > max_retries) return false;
		if(tail.find("ERROR:") == std::string_view::npos) return false; // success or no error text
		if(is_permanent(tail)) return false;
		return is_transient(tail);
	}

	// Exponential backoff: 5s, 15s, 45s, ... capped at 300s.
	inline unsigned backoff_seconds(unsigned attempt)
	{
		unsigned long long wait {5};
		for(unsigned i {1}; i < attempt && wait < 300; ++i) wait *= 3;
		return static_cast<unsigned>(std::min<unsigned long long>(wait, 300));
	}
}
