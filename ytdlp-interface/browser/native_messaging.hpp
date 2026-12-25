#pragma once

// Chrome native messaging: 4-byte little-endian length prefix + UTF-8 JSON body.
// Also validates requests from the browser and builds the inbox file the app polls.
// Pure logic: no Win32 code, so it can be tested anywhere.

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "../json.hpp"
#include "../frame_capture.hpp"

namespace native_messaging
{
	constexpr std::uint32_t max_inbound_bytes {1024 * 1024}; // Chrome limit for messages sent to the host
	constexpr size_t max_url_length {2048};
	constexpr size_t max_sections {50};

	// Encodes one message: length prefix (little-endian) followed by the JSON text.
	inline std::string encode(const nlohmann::json &msg)
	{
		const auto body {msg.dump()};
		const auto n {static_cast<std::uint32_t>(body.size())};
		std::string out;
		out.push_back(static_cast<char>(n & 0xff));
		out.push_back(static_cast<char>((n >> 8) & 0xff));
		out.push_back(static_cast<char>((n >> 16) & 0xff));
		out.push_back(static_cast<char>((n >> 24) & 0xff));
		out += body;
		return out;
	}

	// Reads the length prefix. Returns nullopt if the header is incomplete or the length is over the limit.
	inline std::optional<std::uint32_t> read_length(const std::string &header)
	{
		if(header.size() < 4) return std::nullopt;
		const auto b {[&](size_t i) { return static_cast<std::uint32_t>(static_cast<unsigned char>(header[i])); }};
		const std::uint32_t n {b(0) | (b(1) << 8) | (b(2) << 16) | (b(3) << 24)};
		if(n == 0 || n > max_inbound_bytes) return std::nullopt;
		return n;
	}

	// Parses a request body. Returns nullopt on malformed JSON or wrong types.
	inline std::optional<nlohmann::json> parse_body(const std::string &body)
	{
		auto j = nlohmann::json::parse(body, nullptr, false);
		if(j.is_discarded() || !j.is_object()) return std::nullopt;
		return j;
	}

	inline bool valid_url(const std::string &url)
	{
		if(url.size() > max_url_length) return false;
		if(!(url.starts_with("https://") || url.starts_with("http://"))) return false;
		for(unsigned char c : url)
			if(c <= 0x20 || c == 0x7f) return false; // no spaces or control characters
		return true;
	}

	struct section {
		std::string start; // time text, e.g. "0:30"
		std::string end;   // time text; empty or "end" means the end of the media
	};

	struct request {
		std::string url;
		std::vector<section> sections;
		std::string source {"browser"};
	};

	// Validates a request object (from the browser or from an inbox file).
	// On failure, `error` says why.
	inline std::optional<request> validate(const nlohmann::json &j, std::string *error = nullptr)
	{
		auto fail = [&](const std::string &msg) -> std::optional<request>
		{
			if(error) *error = msg;
			return std::nullopt;
		};
		if(!j.contains("url") || !j["url"].is_string()) return fail("missing url");
		request r;
		r.url = j["url"].get<std::string>();
		if(!valid_url(r.url)) return fail("url must be http(s) without spaces and under 2048 characters");
		if(j.contains("source") && j["source"].is_string()) r.source = j["source"].get<std::string>().substr(0, 32);
		if(j.contains("sections"))
		{
			if(!j["sections"].is_array()) return fail("sections must be a list");
			if(j["sections"].size() > max_sections) return fail("too many sections");
			for(const auto &e : j["sections"])
			{
				if(!e.is_object() || !e.contains("start") || !e["start"].is_string()) return fail("each section needs a start");
				section s;
				s.start = e["start"].get<std::string>();
				if(e.contains("end") && e["end"].is_string()) s.end = e["end"].get<std::string>();
				const double start {frame_capture::parse_seconds(s.start)};
				if(start < 0) return fail("bad section start \"" + s.start + "\"");
				if(!s.end.empty() && s.end != "end")
				{
					const double end {frame_capture::parse_seconds(s.end)};
					if(end < 0 || end <= start) return fail("bad section end \"" + s.end + "\"");
				}
				r.sections.push_back(std::move(s));
			}
		}
		return r;
	}

	inline nlohmann::json to_json(const request &r)
	{
		nlohmann::json j {{"url", r.url}, {"source", r.source}, {"sections", nlohmann::json::array()}};
		for(const auto &s : r.sections)
			j["sections"].push_back({{"start", s.start}, {"end", s.end}});
		return j;
	}

	// File name for an inbox entry: sortable timestamp plus a random suffix to avoid collisions.
	inline std::string inbox_filename(std::uint64_t unix_ms, std::uint32_t random_suffix)
	{
		char buf[64];
		std::snprintf(buf, sizeof buf, "%020llu-%08x.json", static_cast<unsigned long long>(unix_ms), random_suffix);
		return buf;
	}

	// Reads one inbox file. Returns nullopt if it is unreadable or invalid.
	inline std::optional<request> read_inbox_file(const std::filesystem::path &path, std::string *error = nullptr)
	{
		std::error_code ec;
		std::ifstream in {path, std::ios::binary};
		if(!in)
		{
			if(error) *error = "cannot open";
			return std::nullopt;
		}
		std::string body {std::istreambuf_iterator<char> {in}, {}};
		auto j {parse_body(body)};
		if(!j)
		{
			if(error) *error = "not valid JSON";
			return std::nullopt;
		}
		return validate(*j, error);
	}
}
