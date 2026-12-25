#include "../gui.hpp"
#include "../queue_rules.hpp"

bool GUI::fm_playlist_rules(std::string &rules)
{
	using widgets::theme;
	using namespace nana;

	themed_form fm {nullptr, *this, {}, appear::decorate<appear::minimize>{}};
	fm.caption("ytdlp-interface - playlist section rules");
	fm.snap(conf.cbsnap);
	fm.center(680, 340);
	fm.div(R"(vert margin=[15,20,20,20]
		<weight=120 l_help>
		<weight=12>
		<weight=30 <l_rules weight=60> <weight=10> <tbrules>>
		<weight=10>
		<weight=22 l_err>
		<weight=10>
		<weight=35 <> <btnok weight=110> <weight=10> <btncancel weight=110> <>>
	)");

	::widgets::Label l_help {fm, ""}, l_rules {fm, "Rules:"}, l_err {fm, ""};
	::widgets::Textbox tbrules {fm};
	::widgets::Button btnok {fm, "Split"}, btncancel {fm, "Cancel"};
	fm["l_help"] << l_help;
	fm["l_rules"] << l_rules;
	fm["tbrules"] << tbrules;
	fm["l_err"] << l_err;
	fm["btnok"] << btnok;
	fm["btncancel"] << btncancel;

	l_help.typeface(paint::font_info {"Tahoma", 10});
	l_help.text_align(align::left, align_v::top);
	l_help.format(true);
	l_help.caption("Give each playlist entry its own sections. Rules are separated by ';'. "
		"Each rule is <bold>items: start-end</>.\n\n"
		"Items: <bold>3</>, <bold>1-5</> or <bold>1-3,7</>. Times: <bold>[hour:][minute:]second</>, "
		"and <bold>end</> means the end of the media.\n\n"
		"Example: <bold>1-3: 0:30-1:00; 7: 0-30, 45-end</>\n\n"
		"Entries that no rule covers are skipped.");
	tbrules.caption(rules);

	bool accepted {false};
	btnok.events().click([&]
	{
		std::string err;
		const auto text {to_utf8(tbrules.text())};
		if(!queue_rules::parse_rules(text, &err))
		{
			l_err.caption(err);
			return;
		}
		rules = text;
		accepted = true;
		fm.close();
	});
	btncancel.events().click([&] { fm.close(); });

	fm.theme_callback([&](bool dark)
	{
		apply_theme(dark);
		fm.bgcolor(theme::fmbg);
		return false;
	});
	if(conf.cbtheme == 2)
		fm.system_theme(true);
	else fm.dark_theme(conf.cbtheme == 0);

	fm.collocate();
	fm.modality();
	return accepted;
}
