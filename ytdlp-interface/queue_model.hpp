#pragma once

// Queue item data model (schema 2).
//
// Each queue record is the existing JSON object. This model adds its own keys (prefixed by nothing
// special, but listed in `keys` below) and never changes the keys the existing code owns.
// Records without "model_schema" are upgraded: missing keys get defaults, and the schema is stamped.
//
// Pure logic: file access is passed in as functions, so it can be tested without a disk.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "json.hpp"

namespace queue_model
{
	namespace fs = std::filesystem;
	using nlohmann::json;

	constexpr int schema_version {2};

	// Keys this model owns.
	inline constexpr const char *keys[] {
		"model_schema", "state", "model_error", "source", "date_added", "include", "started_by_user", "preset",
		"sections_selected", "sections_done", "size_original", "size_selected", "size_downloaded",
		"output_files", "partial_file",
	};

	enum class status { queued, running, done, error, skipped, pending };

	inline std::string to_text(status s)
	{
		switch(s)
		{
		case status::queued: return "queued";
		case status::running: return "running";
		case status::done: return "done";
		case status::error: return "error";
		case status::skipped: return "skipped";
		case status::pending: return "pending";
		}
		return "queued";
	}

	inline status from_text(const std::string &s)
	{
		if(s == "running") return status::running;
		if(s == "done") return status::done;
		if(s == "error") return status::error;
		if(s == "skipped") return status::skipped;
		if(s == "pending") return status::pending;
		return status::queued; // unknown values fall back to queued
	}

	// Typed view of the model's keys, with defaults for any missing key.
	struct fields {
		status state {status::queued};
		std::string error;
		std::string source {"app"};          // "app" or "extension"
		std::string date_added;              // ISO-8601 text, e.g. "2026-12-27T10:00:00Z"
		bool include {true};                 // extension tasks: include in the active queue
		bool started_by_user {false};        // only items started by the user may auto-start
		std::string preset;
		std::uint64_t sections_selected {1}; // whole video counts as 1
		std::uint64_t sections_done {0};
		std::uint64_t size_original {0};
		std::uint64_t size_selected {0};
		std::uint64_t size_downloaded {0};
		std::vector<std::string> output_files;
		std::string partial_file;
	};

	namespace detail
	{
		template<class T>
		inline T get(const json &j, const char *key, T fallback)
		{
			if(!j.contains(key)) return fallback;
			try { return j.at(key).get<T>(); }
			catch(...) { return fallback; } // wrong type: use the default, never throw
		}
	}

	inline fields read(const json &record)
	{
		fields f;
		f.state = from_text(detail::get<std::string>(record, "state", "queued"));
		f.error = detail::get<std::string>(record, "model_error", "");
		f.source = detail::get<std::string>(record, "source", "app");
		f.date_added = detail::get<std::string>(record, "date_added", "");
		f.include = detail::get<bool>(record, "include", true);
		f.started_by_user = detail::get<bool>(record, "started_by_user", false);
		f.preset = detail::get<std::string>(record, "preset", "");
		f.sections_selected = detail::get<std::uint64_t>(record, "sections_selected", 1);
		f.sections_done = detail::get<std::uint64_t>(record, "sections_done", 0);
		f.size_original = detail::get<std::uint64_t>(record, "size_original", 0);
		f.size_selected = detail::get<std::uint64_t>(record, "size_selected", 0);
		f.size_downloaded = detail::get<std::uint64_t>(record, "size_downloaded", 0);
		f.partial_file = detail::get<std::string>(record, "partial_file", "");
		if(record.contains("output_files") && record["output_files"].is_array())
			for(const auto &p : record["output_files"])
				if(p.is_string()) f.output_files.push_back(p.get<std::string>());
		return f;
	}

	// Writes the model's keys into the record. Existing keys owned by other code are not touched.
	inline void write(json &record, const fields &f)
	{
		record["model_schema"] = schema_version;
		record["state"] = to_text(f.state);
		record["model_error"] = f.error;
		record["source"] = f.source;
		record["date_added"] = f.date_added;
		record["include"] = f.include;
		record["started_by_user"] = f.started_by_user;
		record["preset"] = f.preset;
		record["sections_selected"] = f.sections_selected;
		record["sections_done"] = f.sections_done;
		record["size_original"] = f.size_original;
		record["size_selected"] = f.size_selected;
		record["size_downloaded"] = f.size_downloaded;
		record["output_files"] = f.output_files;
		record["partial_file"] = f.partial_file;
	}

	// The existing code rebuilds a record from its own fields when it saves an item, which would drop
	// the model's keys. This copies them from the stored record into the new one.
	inline void keep_model_fields(const json &stored, json &incoming)
	{
		if(!stored.is_object() || !incoming.is_object()) return;
		for(const char *key : keys)
			if(stored.contains(key) && !incoming.contains(key))
				incoming[key] = stored[key];
	}

	// Upgrades an old record in place. Returns true if anything changed.
	inline bool upgrade(json &record)
	{
		if(!record.is_object()) return false;
		if(record.contains("model_schema") && record["model_schema"].is_number_integer() &&
			record["model_schema"].get<int>() >= schema_version)
			return false;
		write(record, read(record)); // read() applies defaults for missing keys; write() stamps the schema
		return true;
	}

	// Checks the record against the files on disk. Recounts downloaded files and sizes, and returns
	// a message for each problem found. A "done" item with missing files is set to "error".
	inline std::vector<std::string> recalculate(json &record,
		const std::function<bool(const fs::path &)> &exists,
		const std::function<std::uint64_t(const fs::path &)> &size_of)
	{
		std::vector<std::string> issues;
		auto f {read(record)};
		std::uint64_t done {0}, bytes {0};
		for(const auto &p : f.output_files)
		{
			if(exists(p))
			{
				++done;
				bytes += size_of(p);
			}
			else
				issues.push_back("missing output file: " + p);
		}
		if(f.sections_done != done) issues.push_back("sections done corrected from " + std::to_string(f.sections_done) + " to " + std::to_string(done));
		if(f.size_downloaded != bytes) issues.push_back("downloaded size corrected");
		f.sections_done = done;
		f.size_downloaded = bytes;
		if(f.state == status::done && done < f.sections_selected)
		{
			f.state = status::error;
			f.error = "output incomplete: " + std::to_string(done) + " of " + std::to_string(f.sections_selected) + " files on disk";
			issues.push_back("status changed to error: missing files");
		}
		write(record, f);
		return issues;
	}

	// Writes text to a temporary file, then renames it over the target. If anything fails before the
	// rename, the old file stays intact. Returns false on failure.
	inline bool atomic_write(const fs::path &target, const std::string &text)
	{
		const fs::path tmp {fs::path {target}.concat(".tmp")};
		{
			std::ofstream out {tmp, std::ios::binary | std::ios::trunc};
			if(!out) return false;
			out << text;
			out.flush();
			if(!out) return false;
		}
		std::error_code ec;
		fs::rename(tmp, target, ec);
		if(ec)
		{
			fs::remove(tmp, ec);
			return false;
		}
		return true;
	}

	// Copies an existing file to "<name>.bak" before an upgrade writes over it.
	inline bool backup(const fs::path &target)
	{
		std::error_code ec;
		if(!fs::exists(target, ec)) return true;
		const fs::path bak {fs::path {target}.concat(".bak")};
		fs::copy_file(target, bak, fs::copy_options::overwrite_existing, ec);
		return !ec;
	}
}
