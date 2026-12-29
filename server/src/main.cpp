#include "dapi.h"
#include "ReminderJson.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <iostream>
#include <optional>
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

void writeJson(httplib::Response& response, int status, const nlohmann::json& body)
{
	response.status = status;
	response.set_content(body.dump(), "application/json");
}

void writeErrors(httplib::Response& response, int status, const std::vector<std::string>& errors)
{
	writeJson(response, status, nlohmann::json{{"errors", errors}});
}

// The list filter allows the editable text columns. md5 stays out of the query.
const char* filterColumn(const std::string& name)
{
	static const char* columns[]{"name", "type", "login", "hint", "details"};
	const auto         found = std::ranges::find_if(columns, [&](const char* column) { return name == column; });
	return found == std::end(columns) ? nullptr : *found;
}

std::optional<Compare> filterCompare(const std::string& operation)
{
	if (operation == "like") {
		return Compare::Like;
	}
	if (operation == "equal") {
		return Compare::Equal;
	}
	return std::nullopt;
}

std::optional<int> parseId(const std::string& text)
{
	int               value = 0;
	const char* const begin = text.data();
	const char* const end   = begin + text.size();
	const auto [ptr, error] = std::from_chars(begin, end, value);
	if (error != std::errc{} || ptr != end || value < 0) {
		return std::nullopt;
	}
	return value;
}

// rejected means the response is already a 400. filter is set only for a complete query.
struct ListQuery {
	bool                  rejected{false};
	std::optional<Filter> filter;
};

// No query lists everything. Any of column, op, or value requires all three.
ListQuery readFilter(const httplib::Request& request, httplib::Response& response)
{
	ListQuery  query;
	const bool column = request.has_param("column");
	const bool op     = request.has_param("op");
	const bool value  = request.has_param("value");
	if (!column && !op && !value) {
		return query;
	}
	if (!column || !op || !value) {
		writeErrors(response, httplib::StatusCode::BadRequest_400, {"column, op and value are required together"});
		query.rejected = true;
		return query;
	}

	const std::string name    = request.get_param_value("column");
	const char*       allowed = filterColumn(name);
	if (allowed == nullptr) {
		writeErrors(response, httplib::StatusCode::BadRequest_400, {std::format("Unknown column '{}'", name)});
		query.rejected = true;
		return query;
	}
	const std::optional<Compare> compare = filterCompare(request.get_param_value("op"));
	if (!compare) {
		writeErrors(response, httplib::StatusCode::BadRequest_400,
		            {std::format("Unknown operation '{}'", request.get_param_value("op"))});
		query.rejected = true;
		return query;
	}
	query.filter = Filter{allowed, *compare, request.get_param_value("value")};
	return query;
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
	server.Get("/api/v1/reminders", [&dapi](const httplib::Request& request, httplib::Response& response) {
		const ListQuery query = readFilter(request, response);
		if (query.rejected) {
			return;
		}
		const auto listed = dapi.select({}, query.filter);
		if (!listed) {
			writeErrors(response, httplib::StatusCode::InternalServerError_500, listed.errors);
			return;
		}
		writeJson(response, httplib::StatusCode::OK_200, listed.value);
	});
	server.Get("/api/v1/reminders/:id", [&dapi](const httplib::Request& request, httplib::Response& response) {
		const auto param = request.path_params.find("id");
		const auto id    = param == request.path_params.end() ? std::nullopt : parseId(param->second);
		if (!id) {
			writeErrors(response, httplib::StatusCode::BadRequest_400, {"id must be a non-negative integer"});
			return;
		}

		// rowid is not a filter column, so the row is picked out of the full list.
		const auto listed = dapi.getAll();
		if (!listed) {
			writeErrors(response, httplib::StatusCode::InternalServerError_500, listed.errors);
			return;
		}
		const auto found = std::ranges::find_if(listed.value, [&](const Reminder& reminder) {
			return reminder.id == *id;
		});
		if (found == listed.value.end()) {
			writeErrors(response, httplib::StatusCode::NotFound_404, {std::format("No row {}", *id)});
			return;
		}
		writeJson(response, httplib::StatusCode::OK_200, *found);
	});

	std::cout << "Listening on " << host << ':' << port << std::endl;
	if (!server.listen(host, port)) {
		std::cerr << "Failed to listen on " << host << ':' << port << '\n';
		return 1;
	}
	return 0;
}
