#include "dapi.h"
#include "ReminderJson.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <iostream>
#include <string>

namespace {

constexpr const char* host = "127.0.0.1";
constexpr int         port = 8080;

void showErrors(const std::vector<std::string>& errors)
{
	for (const std::string& error : errors) {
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

	Dapi             dapi;
	const CallStatus opened = dapi.init(dbPath);
	if (!opened) {
		showErrors(opened.errors);
		return 1;
	}
	const CallStatus created = dapi.createReminders();
	if (!created) {
		showErrors(created.errors);
		return 1;
	}

	httplib::Server server;
	// Fires for every status >= 400, including a handler that already wrote a body.
	// Leave that body alone. An empty one, such as an unknown route, becomes the JSON error.
	server.set_error_handler([](const httplib::Request&, httplib::Response& response) {
		if (!response.body.empty()) {
			return;
		}
		if (response.status == -1) {
			response.status = httplib::StatusCode::NotFound_404;
		}
		nlohmann::json body;
		body["errors"] = nlohmann::json::array({httplib::status_message(response.status)});
		response.set_content(body.dump(), "application/json");
	});
	server.Get("/api/v1/reminders", [&dapi](const httplib::Request&, httplib::Response& response) {
		const auto listed = dapi.getAll();
		if (!listed) {
			response.status = httplib::StatusCode::InternalServerError_500;
			response.set_content(nlohmann::json{{"errors", listed.errors}}.dump(), "application/json");
			return;
		}
		response.status = httplib::StatusCode::OK_200;
		response.set_content(nlohmann::json(listed.value).dump(), "application/json");
	});

	std::cout << "Listening on " << host << ':' << port << std::endl;
	if (!server.listen(host, port)) {
		std::cerr << "Failed to listen on " << host << ':' << port << '\n';
		return 1;
	}
	return 0;
}
