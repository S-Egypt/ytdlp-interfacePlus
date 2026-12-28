#pragma once

// Queue list view logic: what each row shows, which rows pass the filter and search,
// their sort order, and paging. Pure logic, no GUI code, so it can be tested anywhere.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace queue_view
{
	// One filter at a time (decided: filters do not combine).
	enum class filter { all, only_finished, hide_finished, only_active, only_errors, hide_errors };

	enum class sort_key { index, site, title, status, sections, size, date };

	// Values for one row, computed from the queue item and its model fields.
	struct row {
		size_t index {0};          // position in the queue (the # column)
		std::string site, title, status, date;
		std::string search_text;   // everything searchable, pre-joined by the caller
		bool finished {false}, active {false}, errored {false};
		std::uint64_t done {0}, selected {1};            // sections done / selected
		std::uint64_t original {0}, chosen {0}, downloaded {0};
		bool estimated {false};    // true before the job finishes: sizes are estimates
	};

	// "6/7". A whole video has selected == 1, so it shows "1/1".
	inline std::string sections_text(std::uint64_t done, std::uint64_t selected)
	{
		return std::to_string(done) + "/" + std::to_string(selected);
	}

	// Human-readable size with binary units (KiB, MiB, GiB). Zero shows as "0 B".
	inline std::string human_size(std::uint64_t bytes)
	{
		char buf[32];
		if(bytes < 1024) { std::snprintf(buf, sizeof buf, "%llu B", static_cast<unsigned long long>(bytes)); return buf; }
		const char *units[] {"KB", "MB", "GB", "TB"};
		double v {static_cast<double>(bytes)};
		size_t u {0};
		while(v >= 1024.0 && u < 4) { v /= 1024.0; ++u; }
		std::snprintf(buf, sizeof buf, v < 10 ? "%.1f %s" : "%.0f %s", v, units[u - 1]);
		return buf;
	}

	// "235 MB / 120 MB / 0 B" = original / selected / downloaded. Estimates get a "~" prefix.
	inline std::string size_text(const row &r)
	{
		std::string text {human_size(r.original) + " / " + human_size(r.chosen) + " / " + human_size(r.downloaded)};
		return r.estimated ? "~" + text : text;
	}

	inline bool matches_filter(const row &r, filter f)
	{
		switch(f)
		{
		case filter::all: return true;
		case filter::only_finished: return r.finished;
		case filter::hide_finished: return !r.finished;
		case filter::only_active: return r.active;
		case filter::only_errors: return r.errored;
		case filter::hide_errors: return !r.errored;
		}
		return true;
	}

	inline std::string lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return s;
	}

	// Case-insensitive substring match. An empty search matches everything.
	inline bool matches_search(const row &r, const std::string &text)
	{
		if(text.empty()) return true;
		return lower(r.search_text).find(lower(text)) != std::string::npos;
	}

	namespace detail
	{
		inline bool less_by(const row &a, const row &b, sort_key k)
		{
			switch(k)
			{
			case sort_key::index: return a.index < b.index;
			case sort_key::site: return lower(a.site) < lower(b.site);
			case sort_key::title: return lower(a.title) < lower(b.title);
			case sort_key::status: return lower(a.status) < lower(b.status);
			case sort_key::sections:
				// compare by done/selected ratio, then by done
				if(a.selected != b.selected) return a.done * b.selected < b.done * a.selected;
				return a.done < b.done;
			case sort_key::size: return a.downloaded < b.downloaded;
			case sort_key::date: return a.date < b.date; // ISO-8601 text sorts correctly
			}
			return false;
		}
	}

	// Rows that pass the filter and search, in sort order. Returns indices into `rows`.
	inline std::vector<size_t> visible(const std::vector<row> &rows, filter f, const std::string &search,
		sort_key key, bool descending)
	{
		std::vector<size_t> out;
		for(size_t i {0}; i < rows.size(); ++i)
			if(matches_filter(rows[i], f) && matches_search(rows[i], search))
				out.push_back(i);
		std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b)
		{
			const bool lt {detail::less_by(rows[a], rows[b], key)};
			const bool gt {detail::less_by(rows[b], rows[a], key)};
			return descending ? gt : lt;
		});
		return out;
	}

	// Paging. The current page is clamped into range, so the view never points past the end.
	struct page {
		size_t page_size {50};
		size_t count {0};    // rows after filter and search
		size_t pages {1};
		size_t current {0};  // 0-based
		size_t first {0}, last {0}; // [first, last) indices into the visible list
	};

	inline page make_page(size_t count, size_t page_size, size_t current)
	{
		page p;
		p.page_size = page_size == 0 ? 50 : page_size;
		p.count = count;
		p.pages = count == 0 ? 1 : (count + p.page_size - 1) / p.page_size;
		p.current = std::min(current, p.pages - 1);
		p.first = p.current * p.page_size;
		p.last = std::min(p.first + p.page_size, count);
		return p;
	}

	// The rows on one page, taken from the visible list.
	inline std::vector<size_t> page_rows(const std::vector<size_t> &visible_list, const page &p)
	{
		return std::vector<size_t>(visible_list.begin() + static_cast<std::ptrdiff_t>(p.first),
			visible_list.begin() + static_cast<std::ptrdiff_t>(p.last));
	}
}
