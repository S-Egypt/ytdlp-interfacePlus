#pragma once

// Pure logic for queue work: per-entry playlist section rules, bulk action targets,
// and whether a new item starts automatically. No GUI or Win32 code, so it can be tested anywhere.

#include <cctype>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "frame_capture.hpp"

namespace queue_rules
{
	// A time range in seconds. end < 0 means "to the end of the media".
	struct range {
		double start {0};
		double end {-1};
	};

	struct entry_rule {
		std::vector<std::pair<size_t, size_t>> items; // 1-based inclusive playlist index ranges
		std::vector<range> sections;
	};

	namespace detail
	{
		inline std::string trim(const std::string &s)
		{
			size_t b {0}, e {s.size()};
			while(b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
			while(e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
			return s.substr(b, e - b);
		}

		inline std::vector<std::string> split(const std::string &s, char sep)
		{
			std::vector<std::string> out;
			size_t start {0};
			while(true)
			{
				const auto pos {s.find(sep, start)};
				out.push_back(trim(s.substr(start, pos == std::string::npos ? std::string::npos : pos - start)));
				if(pos == std::string::npos) break;
				start = pos + 1;
			}
			return out;
		}

		inline std::optional<size_t> parse_index(const std::string &s)
		{
			if(s.empty()) return std::nullopt;
			size_t v {0};
			for(char c : s)
			{
				if(!std::isdigit(static_cast<unsigned char>(c))) return std::nullopt;
				v = v * 10 + static_cast<size_t>(c - '0');
			}
			return v == 0 ? std::nullopt : std::optional<size_t> {v};
		}
	}

	// Grammar, one rule per ';':   <items> : <start>-<end> [, <start>-<end>]...
	//   items:  "3", "1-5", or a comma list "1-3,7"
	//   times:  [h:][m:]s, and "end" or an empty end means "to the end"
	// Example: "1-3: 0:30-1:00; 7: 0-30, 45-end"
	inline std::optional<std::vector<entry_rule>> parse_rules(const std::string &text, std::string *error = nullptr)
	{
		auto fail = [&](const std::string &msg) -> std::optional<std::vector<entry_rule>>
		{
			if(error) *error = msg;
			return std::nullopt;
		};
		std::vector<entry_rule> rules;
		for(const auto &chunk : detail::split(text, ';'))
		{
			if(chunk.empty()) continue;
			const auto colon {chunk.find(':')};
			if(colon == std::string::npos) return fail("missing ':' in \"" + chunk + "\"");
			entry_rule rule;
			for(const auto &part : detail::split(chunk.substr(0, colon), ','))
			{
				const auto dash {part.find('-')};
				const auto a {detail::parse_index(part.substr(0, dash))};
				const auto b {dash == std::string::npos ? a : detail::parse_index(part.substr(dash + 1))};
				if(!a || !b || *b < *a) return fail("bad item range \"" + part + "\"");
				rule.items.emplace_back(*a, *b);
			}
			for(const auto &part : detail::split(chunk.substr(colon + 1), ','))
			{
				const auto dash {part.find('-')};
				if(dash == std::string::npos) return fail("section needs start-end: \"" + part + "\"");
				const auto startstr {detail::trim(part.substr(0, dash))};
				auto endstr {detail::trim(part.substr(dash + 1))};
				const double start {frame_capture::parse_seconds(startstr)};
				if(start < 0) return fail("bad start time \"" + startstr + "\"");
				range r {start, -1};
				if(!endstr.empty() && endstr != "end")
				{
					r.end = frame_capture::parse_seconds(endstr);
					if(r.end < 0 || r.end <= start) return fail("bad end time \"" + endstr + "\"");
				}
				rule.sections.push_back(r);
			}
			rules.push_back(std::move(rule));
		}
		return rules;
	}

	// Sections for one playlist entry (1-based index). Every matching rule contributes its sections, in order.
	// An empty result means the entry downloads whole, unless a rule set exists and matches nothing (then
	// the caller should skip it). Use `matched` to tell those apart.
	inline std::vector<range> sections_for(const std::vector<entry_rule> &rules, size_t index, bool *matched = nullptr)
	{
		std::vector<range> out;
		bool any {false};
		for(const auto &rule : rules)
			for(const auto &[a, b] : rule.items)
				if(index >= a && index <= b)
				{
					any = true;
					out.insert(out.end(), rule.sections.begin(), rule.sections.end());
					break;
				}
		if(matched) *matched = any;
		return out;
	}

	// Seconds -> "h:mm:ss" or "m:ss" (whole seconds), in the format the sections dialog accepts.
	inline std::string to_timestring(double seconds)
	{
		const auto total {static_cast<unsigned long long>(seconds < 0 ? 0 : seconds + 0.5)};
		const auto h {total / 3600}, m {(total / 60) % 60}, sec {total % 60};
		char buf[32];
		if(h) std::snprintf(buf, sizeof buf, "%llu:%02llu:%02llu", h, m, sec);
		else if(m) std::snprintf(buf, sizeof buf, "%llu:%02llu", m, sec);
		else std::snprintf(buf, sizeof buf, "%llu", sec);
		return buf;
	}

	// Bulk actions on the queue. The planner returns the indices of items the action applies to.
	enum class bulk_action { start, stop, retry_errors, clear_done, skip };

	inline bool status_is(const std::string &status, const char *prefix)
	{
		return status.starts_with(prefix);
	}

	// `statuses` are the queue's status texts, in queue order.
	inline std::vector<size_t> bulk_targets(const std::vector<std::string> &statuses, bulk_action action)
	{
		std::vector<size_t> out;
		for(size_t i {0}; i < statuses.size(); ++i)
		{
			const auto &s {statuses[i]};
			bool hit {false};
			switch(action)
			{
			case bulk_action::start:
				hit = s == "queued" || status_is(s, "stopped");
				break;
			case bulk_action::stop:
				hit = s == "started" || s.find('%') != std::string::npos || s == "downloading";
				break;
			case bulk_action::retry_errors:
				hit = s == "error";
				break;
			case bulk_action::clear_done:
				hit = s == "done";
				break;
			case bulk_action::skip:
				hit = s == "queued" || status_is(s, "stopped") || s == "error";
				break;
			}
			if(hit) out.push_back(i);
		}
		return out;
	}

	// A new item starts without the user only if the download dialog's auto-download box was checked.
	// The box is unchecked by default, so new items wait in the queue.
	inline bool autostart_new_item(bool dialog_checkbox) { return dialog_checkbox; }
}
