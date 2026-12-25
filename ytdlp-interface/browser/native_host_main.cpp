// ytdlp-interface-host.exe: launched by Chrome for native messaging.
// Reads length-prefixed JSON requests on stdin, validates them, writes them to the inbox,
// and answers on stdout. The running app picks the inbox entries up by polling.

#include <chrono>
#include <cstdio>
#include <iostream>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "inbox_reader.hpp"

namespace
{
	void reply(const nlohmann::json &j)
	{
		const auto frame {native_messaging::encode(j)};
		std::cout.write(frame.data(), static_cast<std::streamsize>(frame.size()));
		std::cout.flush();
	}

	std::uint64_t now_ms()
	{
		return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now().time_since_epoch()).count());
	}
}

int main()
{
#ifdef _WIN32
	_setmode(_fileno(stdin), _O_BINARY);
	_setmode(_fileno(stdout), _O_BINARY);
#endif
	const auto inbox {inbox_reader::default_inbox_dir()};
	while(true)
	{
		std::string header(4, '\0');
		if(!std::cin.read(header.data(), 4)) break; // browser closed the pipe
		const auto len {native_messaging::read_length(header)};
		if(!len)
		{
			reply({{"ok", false}, {"error", "bad message length"}});
			break; // the stream cannot be resynchronised after a bad header
		}
		std::string body(*len, '\0');
		if(!std::cin.read(body.data(), static_cast<std::streamsize>(*len))) break;

		const auto j {native_messaging::parse_body(body)};
		if(!j)
		{
			reply({{"ok", false}, {"error", "message is not a JSON object"}});
			continue;
		}
		const std::string type {j->contains("type") && (*j)["type"].is_string() ? (*j)["type"].get<std::string>() : "add"};
		if(type == "ping")
		{
			reply({{"ok", true}, {"version", 1}, {"inbox", inbox.string()}});
			continue;
		}
		if(type != "add")
		{
			reply({{"ok", false}, {"error", "unknown type"}});
			continue;
		}
		std::string error;
		auto req {native_messaging::validate(*j, &error)};
		if(!req)
		{
			reply({{"ok", false}, {"error", error}});
			continue;
		}
		req->source = "chrome";
		const auto path {inbox_reader::write_request(inbox, *req, now_ms())};
		if(path.empty())
			reply({{"ok", false}, {"error", "could not write to the inbox"}});
		else
			reply({{"ok", true}, {"queued", true}});
	}
	return 0;
}
