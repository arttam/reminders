#include "dapi.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <iostream>
#include <string>

namespace {

constexpr const char* host = "127.0.0.1";
constexpr int         port = 8080;

void showErrors(const Dapi& dapi)
{
	for (const std::string& error : dapi.errors()) {
		std::cerr << error << '\n';
	}
}

} // namespace

int main(int argc, char** argv)
{
	if (argc > 2) {
		std::cerr << "Use: reminder-server [database]\n";
		return 2;
	}
	const char* dbPath = argc == 2 ? argv[1] : "reminders.db";

	Dapi dapi;
	if (!dapi.init(dbPath)) {
		showErrors(dapi);
		return 1;
	}
	if (!dapi.createReminders()) {
		showErrors(dapi);
		return 1;
	}

	httplib::Server server;
	server.Get("/api/v1/reminders", [&dapi](const httplib::Request&, httplib::Response& response) {
		const Reminders                rows   = dapi.getAll();
		const std::vector<std::string> errors = dapi.errors();
		if (!errors.empty()) {
			response.status = httplib::StatusCode::InternalServerError_500;
			response.set_content(nlohmann::json{{"errors", errors}}.dump(), "application/json");
			return;
		}
		response.status = httplib::StatusCode::OK_200;
		response.set_content(nlohmann::json(rows).dump(), "application/json");
	});

	std::cout << "Listening on " << host << ':' << port << std::endl;
	if (!server.listen(host, port)) {
		std::cerr << "Failed to listen on " << host << ':' << port << '\n';
		return 1;
	}
	return 0;
}
