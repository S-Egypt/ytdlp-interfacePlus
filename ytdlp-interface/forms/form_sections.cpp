#include "../gui.hpp"
#include <regex>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string_view>
#include "../storyboard.hpp"
#include "../storyboard_image.hpp"
#include "../frame_capture.hpp"
#include "../format_cap.hpp"


void GUI::fm_sections()
{
	using widgets::theme;
	using std::string;
	using namespace nana;

	auto &bottom {bottoms.current()};
	themed_form fm {nullptr, *this, {}, appear::decorate<appear::minimize>{}};
	fm.caption(title + " - media sections");
	fm.snap(conf.cbsnap);
	fm.center(788, 900);
	fm.div(R"(vert margin=[15,20,20,20] 
		<weight=115 <l_help>> <weight=20> 
		<weight=25
			<l_start weight=142> <weight=10> <tbfirst weight=80> <weight=10> <l_end weight=16> <weight=10> <tbsecond weight=80>
			<weight=20> <btnadd weight=100> <weight=20> <btnremove weight=150> <weight=20> <btnclear weight=90>
		>
		<weight=30 <btnstory weight=150> <weight=10> <btnframe weight=150> <weight=10> <l_fr weight=70> <tbres weight=60>>
		<weight=10>
		<weight=220 <pic_sb>>
		<weight=10>
		<weight=25 <cbmerge weight=330> <weight=10> <l_est>>
		<weight=10>
		<weight=20> <lbs> <weight=20> 
		<weight=35 <> <btnclose weight=100> <>>
	)");

	class tbox : public ::widgets::Textbox
	{
	public:
		tbox(window parent) : Textbox(parent)
		{
			multi_lines(false);
			text_align(align::center);
			typeface(paint::font_info {"Segoe UI", 11});
			caption("0");
			set_accept([this](char c)
			{
				if(c == keyboard::paste)
				{
					std::string cliptext {to_utf8(util::get_clipboard_text())}, pasted;
					for(auto c : cliptext)
						if(isdigit(c) || c == ':')
							pasted += c;
					if(!pasted.empty())
					{
						util::set_clipboard_text(0, to_wstring(pasted.substr(0, 9)));
						select(true);
						paste();
					}
					return false;
				}
				const auto selpoints {selection()};
				const auto selcount {selpoints.second.x - selpoints.first.x};
				return c == keyboard::backspace || c == keyboard::del || c == keyboard::undo || c == keyboard::redo || c == keyboard::cut ||
					(text().size() < 9 && (isdigit(c) || c == ':'));
			});
			events().focus([this](const arg_focus &arg)
			{
				if(arg.getting)
					select(true);
				else select(false);
			});
		}
	};

	::widgets::Text l_start {fm, "Define section from"}, l_end {fm, "to"};
	::widgets::Label l_help {fm, ""};
	::widgets::Button btnadd {fm, "Add to list", true}, btnremove {fm, "Remove from list", true}, btnclear {fm, "Clear list", true},
		btnclose {fm, "Close"};
	::widgets::Listbox lbs {fm, nullptr, true};
	tbox tbfirst {fm}, tbsecond {fm};
	::widgets::Button btnstory {fm, "Show storyboard frame", true}, btnframe {fm, "Save frame to file", true};
	::widgets::Label l_fr {fm, "Height:"}, l_est {fm, ""};
	tbox tbres {fm};
	::widgets::cbox cbmerge {fm, "Merge sections into one file after download"};
	nana::picture pic_sb {fm};
	pic_sb.stretchable(true);
	pic_sb.align(align::center, align_v::center);

	fm["l_help"] << l_help;
	fm["l_start"] << l_start;
	fm["l_end"] << l_end;
	fm["tbfirst"] << tbfirst;
	fm["tbsecond"] << tbsecond;
	fm["lbs"] << lbs;
	fm["btnclose"] << btnclose;
	fm["btnadd"] << btnadd;
	fm["btnremove"] << btnremove;
	fm["btnclear"] << btnclear;
	fm["btnstory"] << btnstory;
	fm["btnframe"] << btnframe;
	fm["l_fr"] << l_fr;
	fm["tbres"] << tbres;
	fm["cbmerge"] << cbmerge;
	fm["l_est"] << l_est;
	fm["pic_sb"] << pic_sb;

	lbs.sortable(false);
	lbs.show_header(false);
	lbs.enable_single(true, false);
	lbs.typeface(paint::font_info {"Calibri", 12});
	lbs.scheme().item_height_ex = 8;
	tbfirst.focus();

	l_help.typeface(paint::font_info {"Tahoma", 10});
	l_help.text_align(align::left, align_v::top);
	l_help.format(true);
	std::string helptext {"Here you can tell yt-dlp to download only a section (or multiple sections) of the media. "
		"Define a section by specifying a start point and an end point, then add it to the list. The time points are "
		"in the format <bold color=0x>[hour:][minute:]second</>.\n\nFor example, <bold color=0x>54</> means second 54, "
		"<bold color=0x>9:54</> means minute 9 second 54, "
		"and <bold color=0x>1:9:54</> means hour 1 minute 9 second 54.\nTo indicate the end of the media, put <bold color=0x>0</> "
		"in the \"to\" field or leave it blank. \n\nThe downloading of sections is done through FFmpeg (which is much slower), "
		"and each section is downloaded to its own file."};

	for(auto &val : bottom.sections)
	{
		const auto text {to_utf8(val.first.empty() ? L"0" : val.first) + " -> " +
			(val.second.empty() || val.second == L"0" ? "end" : to_utf8(val.second))};
		lbs.at(0).push_back(text);
		lbs.at(0).back().value(val);
	}

	lbs.events().selected([&](const arg_listbox &arg)
	{
		if(arg.item.selected())
		{
			try
			{
				auto val {arg.item.value<std::pair<std::wstring, std::wstring>>()};
				tbfirst.caption(val.first);
				tbsecond.caption(val.second);
			}
			catch(...) {}
		}
	});

	if(lbs.at(0).size())
		lbs.at(0).at(0).select(true);

	tbsecond.events().key_press([&](const arg_keyboard &arg)
	{
		if(arg.key == keyboard::enter)
			btnadd.events().click.emit({}, btnadd);
	});

	tbfirst.events().key_press([&](const arg_keyboard &arg)
	{
		if(arg.key == keyboard::enter)
			tbsecond.focus();
	});

	btnclose.events().click([&] { fm.close(); });
	btnclear.events().click([&] { lbs.clear(); tbfirst.caption(""); tbsecond.caption(""); });

	btnremove.events().click([&]
	{
		auto sel {lbs.selected()};
		if(!sel.empty())
			lbs.erase(lbs.at(sel.front()));
		tbfirst.caption("");
		tbsecond.caption("");
		tbfirst.focus();
	});

	btnadd.events().click([&]
	{
		using namespace std;

		struct timepoint
		{
			timepoint(string str)
			{
				vector<int> vals, hms {0, 0, 0};
				stringstream ss {str};
				for(string val; getline(ss, val, ':');)
					vals.push_back(stoi(val));
				for(auto it_src {vals.rbegin()}, it_dest {hms.rbegin()}; it_src != vals.rend(); it_src++, it_dest++)
					*it_dest = *it_src;
				value = chrono::hours {hms[0]} + chrono::minutes{hms[1]} + chrono::seconds{hms[2]};
			}
			bool operator < (const timepoint &o) { return value < o.value; }
			bool operator > (const timepoint &o) { return value > o.value; }
			//bool operator == (const timepoint &o) { return  value == o.value; }
			bool equal(const timepoint &o) { return value == o.value; }
		private:
			chrono::seconds value;
		};

		auto first {tbfirst.text()}, second {tbsecond.text()};
		if(first.empty()) first = '0';
		if(second.empty()) second = '0';
		timepoint tp1 {first}, tp2 {second};
		if(first == "0" && second == "0")
		{
			(::widgets::msgbox {fm, "validation error"}.icon(nana::msgbox::icon_error) << "section spans entire length")();
			return;
		}
		if(tp1.equal(tp2))
		{
			(::widgets::msgbox {fm, "validation error"}.icon(nana::msgbox::icon_error) << "timepoints are identical")();
			return;
		}
		else if(tp1 > tp2 && second != "0")
		{
			(::widgets::msgbox {fm, "validation error"}.icon(nana::msgbox::icon_error) << "second timepoint precedes the first one")();
			return;
		}


		const auto text {first + " -> " + (second == "0" ? "end" : second)};
		for(auto item : lbs.at(0))
			if(item.text(0) == text)
			{
				item.select(true);
				return;
			}
		lbs.at(0).append(text).select(true);
		lbs.at(0).back().value(make_pair<wstring, wstring>(to_wstring(first), to_wstring(second)));
		tbfirst.focus();
	});


	// ---- live size estimate for the time fields
	auto update_est = [&]
	{
		const auto start {frame_capture::parse_seconds(to_utf8(tbfirst.text()))};
		const auto endtxt {to_utf8(tbsecond.text())};
		const double duration {bottom.vidinfo_contains("duration") && bottom.vidinfo["duration"].is_number() ? bottom.vidinfo["duration"].get<double>() : 0.0};
		double end {endtxt.empty() || endtxt == "0" ? duration : frame_capture::parse_seconds(endtxt)};
		if(start < 0 || end < 0 || end <= start || duration <= 0)
		{
			l_est.caption("");
			return;
		}
		const double tbr {bottom.vidinfo_contains("formats") ? format_cap::total_tbr(bottom.vidinfo["formats"]) : 0.0};
		const auto bytes {format_cap::estimate_bytes_for_seconds(tbr, end - start)};
		l_est.caption(bytes ? "about " + util::int_to_filesize(bytes) + " for " + std::to_string(static_cast<long long>(end - start)) + " s" : "");
	};
	tbfirst.events().text_changed([&] { update_est(); });
	tbsecond.events().text_changed([&] { update_est(); });
	update_est();

	cbmerge.check(conf.merge_sections);
	cbmerge.events().checked([&] { conf.merge_sections = cbmerge.checked(); });

	// ---- storyboard preview: decode the sprite sheet, crop the tile for the time, show it stretched to the box
	auto sheet_cache {std::make_shared<std::map<std::string, storyboard_image::rgb_image>>()};
	btnstory.events().click([&]
	{
		const auto sheet {bottom.vidinfo_contains("formats") ? storyboard::pick_from_formats(bottom.vidinfo["formats"]) : std::nullopt};
		if(!sheet)
		{
			(::widgets::msgbox {fm, "storyboard"}.icon(nana::msgbox::icon_error) << "no storyboard is available for this video")();
			return;
		}
		const auto seconds {frame_capture::parse_seconds(to_utf8(tbfirst.text()))};
		const auto loc {seconds < 0 ? std::nullopt : storyboard::locate(*sheet, seconds)};
		if(!loc)
		{
			(::widgets::msgbox {fm, "storyboard"}.icon(nana::msgbox::icon_error) << "the start time is outside the storyboard")();
			return;
		}
		const auto &url {sheet->fragments[loc->fragment_index].url};
		auto &img {(*sheet_cache)[url]};
		if(img.pixels.empty())
		{
			std::string err;
			const auto bytes {util::get_inet_res(url, &err)};
			std::vector<std::uint8_t> data {bytes.begin(), bytes.end()};
			if(!storyboard_image::decode_jpeg(data, img))
			{
				sheet_cache->erase(url);
				(::widgets::msgbox {fm, "storyboard"}.icon(nana::msgbox::icon_error) << "could not load the storyboard image")();
				return;
			}
		}
		storyboard_image::rgb_image tile;
		std::vector<std::uint8_t> jpeg;
		if(!storyboard_image::crop(img, loc->x, loc->y, loc->width, loc->height, tile) || !storyboard_image::encode_jpeg(tile, 92, jpeg))
			return;
		nana::paint::image pimg;
		pimg.open(jpeg.data(), jpeg.size());
		if(!pimg.empty())
			pic_sb.load(pimg);
	});

	// ---- save one exact frame: resolve the stream URL for the chosen height, then seek with ffmpeg
	btnframe.events().click([&]
	{
		const auto seconds {frame_capture::parse_seconds(to_utf8(tbfirst.text()))};
		if(seconds < 0)
		{
			(::widgets::msgbox {fm, "frame"}.icon(nana::msgbox::icon_error) << "enter a valid start time first")();
			return;
		}
		const auto height_txt {to_utf8(tbres.text())};
		const unsigned height {height_txt.empty() ? 0u : static_cast<unsigned>(std::stoul(height_txt))};
		const auto page {to_utf8(bottom.url)};
		const auto ytdlp {L'"' + conf.ytdlp_path.wstring() + L"\" "};
		const auto resolved {util::run_piped_process(ytdlp + to_wstring(frame_capture::resolve_stream_args(page, height)))};
		std::string stream;
		std::istringstream lines {resolved};
		for(std::string line; std::getline(lines, line);)
		{
			while(!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
			if(line.starts_with("http")) { stream = line; break; }
		}
		if(stream.empty())
		{
			(::widgets::msgbox {fm, "frame"}.icon(nana::msgbox::icon_error) << "could not get a stream URL for this video:\n\n" << resolved)();
			return;
		}
		std::string name {bottom.media_title.empty() ? std::string {"frame"} : bottom.media_title};
		for(auto &c : name)
			if(std::string_view {"\\/:*?\"<>|"}.find(c) != std::string_view::npos) c = '_';
		auto stamp {frame_capture::timestamp(seconds)};
		for(auto &c : stamp)
			if(c == ':') c = '-';
		const auto out {bottom.outpath / (to_wstring(name + " frame " + stamp) + L".jpg")};
		const auto ffmpeg {conf.ffmpeg_path.empty() ? fs::path {"ffmpeg.exe"} : conf.ffmpeg_path / "ffmpeg.exe"};
		const auto ffout {util::run_piped_process(L'"' + ffmpeg.wstring() + L"\" " + to_wstring(frame_capture::grab_frame_args(stream, seconds, to_utf8(out.wstring()))))};
		std::error_code ec;
		if(fs::exists(out, ec))
			(::widgets::msgbox {fm, "frame saved"} << "saved to:\n" << out.wstring())();
		else
			(::widgets::msgbox {fm, "frame"}.icon(nana::msgbox::icon_error) << "ffmpeg did not create the frame:\n\n" << ffout)();
	});

	fm.events().unload([&]
	{
		bottom.sections.clear();
		for(auto item : lbs.at(0))
			bottom.sections.push_back(item.value<std::pair<std::wstring, std::wstring>>());
	});

	fm.theme_callback([&](bool dark)
	{
		apply_theme(dark);
		fm.bgcolor(theme::fmbg);
		l_help.caption(std::regex_replace(helptext, std::regex {"\\b(0x)"}, theme::is_dark() ? "0xf5c040" : "0x4C4C9C"));
		return false;
	});

	if(conf.cbtheme == 2)
		fm.system_theme(true);
	else fm.dark_theme(conf.cbtheme == 0);

	fm.collocate();
	lbs.append_header("", lbs.size().width - fm.dpi_scale(25));
	fm.modality();
}