#include "dapi.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <ranges>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

void showErrors(const std::vector<std::string>& errors)
{
	for (const auto& error : errors) {
		std::cerr << error << '\n';
	}
}

// "name like %x%" or "login = ada". The value is the rest of the line, quotes not required.
std::optional<Filter> parseFilter(const std::string& text)
{
	const std::size_t columnEnd = text.find(' ');
	if (columnEnd == std::string::npos || columnEnd == 0) {
		return std::nullopt;
	}
	const std::size_t compareEnd = text.find(' ', columnEnd + 1);
	if (compareEnd == std::string::npos) {
		return std::nullopt;
	}

	const std::string compare = text.substr(columnEnd + 1, compareEnd - columnEnd - 1);
	Filter            filter{text.substr(0, columnEnd), Compare::Like, text.substr(compareEnd + 1)};
	if (compare == "=") {
		filter.compare = Compare::Equal;
	}
	else if (compare != "like") {
		return std::nullopt;
	}
	return filter;
}

std::vector<std::string> split(const std::string& text, char separator)
{
	// An empty line is one empty field. views::split yields no parts for an empty range.
	if (text.empty()) {
		return {""};
	}
	std::vector<std::string> parts;
	for (const auto part : text | std::views::split(std::views::single(separator))) {
		parts.emplace_back(part.begin(), part.end());
	}
	return parts;
}

std::optional<int> parseRowId(const std::string& text)
{
	int value = 0;
	const char* const begin = text.data();
	const char* const end   = begin + text.size();
	const auto [ptr, error] = std::from_chars(begin, end, value);
	if (error != std::errc{} || ptr != end || value < 0) {
		return std::nullopt;
	}
	return value;
}

// "name=Ada|hint=it's a hint". The value is everything after the first '='.
std::optional<std::unordered_map<std::string, std::string>> parseAssignments(const std::string& text)
{
	if (text.empty()) {
		return std::nullopt;
	}
	std::unordered_map<std::string, std::string> values;
	for (const std::string& part : split(text, '|')) {
		const std::size_t eq = part.find('=');
		if (eq == std::string::npos || eq == 0) {
			return std::nullopt;
		}
		values[part.substr(0, eq)] = part.substr(eq + 1);
	}
	return values;
}

} // namespace

int main(int argc, char** argv)
{
	std::filesystem::path dbPath(argv[0]);
	dbPath.replace_filename("reminders.db");

	Dapi dapi;
	const CallStatus opened = dapi.init(dbPath.c_str());
	if (!opened) {
		std::cerr << "Failed to open " << dbPath << '\n';
		showErrors(opened.errors);
		return 1;
	}
	const CallStatus created = dapi.createReminders();
	if (!created) {
		std::cerr << "Failed to create reminders table in " << dbPath << '\n';
		showErrors(created.errors);
		return 1;
	}

	auto widths = dapi.getFieldsMaxLen();
	if (!widths || widths.value.size() < 7) {
		std::cerr << "Could not read column widths from " << dbPath << '\n';
		showErrors(widths.errors);
		return 1;
	}
	std::vector<int> fieldMaxLen = std::move(widths.value);

	std::vector<Reminder> reminders;
	std::string           command;

	const auto showReminders([&reminders, &fieldMaxLen]() {
		if (reminders.empty()) {
			std::cout << "Nothing to show, reminders are empty\n";
			return;
		}
		for (const auto& r : reminders) {
			std::cout << std::right << std::setw(fieldMaxLen[0] + 1) << r.id << "| " << std::left
			          << std::setw(fieldMaxLen[1] + 1) << r.name << "| " << std::setw(fieldMaxLen[2] + 1) << r.type
			          << "| " << std::setw(fieldMaxLen[3] + 1) << r.login << "| " << std::setw(fieldMaxLen[4] + 1)
			          << r.md5 << "| " << std::setw(fieldMaxLen[5] + 1) << r.hint << "| "
			          << std::setw(fieldMaxLen[6] + 1) << r.details << '\n';
		}
	});

	const auto listReminders([&]() {
		CallResult<Reminders> listed;
		if (command.size() == 1) {
			listed = dapi.getAll();
		}
		else {
			std::string order{"rowid"};
			switch (command[1]) {
				case 'n':
				case 'N':
					order = "name";
					break;
				case 't':
				case 'T':
					order = "type";
					break;
				case 'l':
				case 'L':
					order = "login";
					break;
				default:
					std::cout << "Unknown order '" << command[1] << "', using rowid\n";
					break;
			}
			listed = dapi.select(order);
		}
		reminders = std::move(listed.value);
		showErrors(listed.errors);
		return true;
	});

	const auto searchReminders([&]() {
		if (command.size() < 2) {
			std::cout << "Search needs a condition. Try: sn name, or s name like %x%\n";
			return false;
		}

		std::optional<Filter> filter;
		const std::string     value = command.size() > 3 ? command.substr(3) : std::string{};
		switch (command[1]) {
			case 'n':
			case 'N':
				filter = Filter{"name", Compare::Like, value};
				break;
			case 'l':
			case 'L':
				filter = Filter{"login", Compare::Like, value};
				break;
			case 't':
			case 'T':
				filter = Filter{"type", Compare::Like, value};
				break;
			case ' ':
				filter = parseFilter(command.substr(2));
				if (!filter) {
					std::cout << "Use: s <column> like <text>   or   s <column> = <text>\n";
					return false;
				}
				break;
			default:
				std::cout << "Unknown search '" << command[1] << "'. Use sn, sl, st, or s <column> like <text>\n";
				return false;
		}

		const char* compare = filter->compare == Compare::Equal ? "=" : "like";
		std::cout << "Searching " << filter->column << ' ' << compare << ' ' << filter->value << '\n';
		const auto listed = dapi.select({}, *filter);
		reminders         = listed.value;
		showErrors(listed.errors);
		return true;
	});

	const auto refreshWidths([&]() {
		auto next = dapi.getFieldsMaxLen();
		if (!next || next.value.size() < 7) {
			showErrors(next.errors);
			return;
		}
		fieldMaxLen = std::move(next.value);
	});

	const auto rowExists([&](int rowId) {
		const auto listed = dapi.getAll();
		showErrors(listed.errors);
		if (!listed) {
			return false;
		}
		if (std::ranges::any_of(listed.value, [rowId](const Reminder& reminder) { return reminder.id == rowId; })) {
			return true;
		}
		std::cout << "No row " << rowId << '\n';
		return false;
	});

	const auto addReminder([&]() {
		if (command.size() < 3 || command[1] != ' ') {
			std::cout << "Use: a name|type|login|md5|hint|details\n";
			return;
		}
		const std::vector<std::string> fields = split(command.substr(2), '|');
		if (fields.size() != 6) {
			std::cout << "Add needs 6 fields: name|type|login|md5|hint|details\n";
			return;
		}
		const Reminder       reminder{-1, fields[0], fields[1], fields[2], fields[3], fields[4], fields[5]};
		const CallStatus inserted = dapi.insert(reminder);
		if (!inserted) {
			showErrors(inserted.errors);
			return;
		}
		refreshWidths();
		std::cout << "Added\n";
	});

	const auto editReminder([&]() {
		if (command.size() < 3 || command[1] != ' ') {
			std::cout << "Use: e <rowid> name=Ada|hint=new hint\n";
			return;
		}
		const std::string rest = command.substr(2);
		const std::size_t gap  = rest.find(' ');
		if (gap == std::string::npos) {
			std::cout << "Use: e <rowid> column=value|column=value\n";
			return;
		}
		const std::optional<int> rowId = parseRowId(rest.substr(0, gap));
		const auto values = parseAssignments(rest.substr(gap + 1));
		if (!rowId || !values) {
			std::cout << "Use: e <rowid> column=value|column=value\n";
			return;
		}
		if (!rowExists(*rowId)) {
			return;
		}
		const CallStatus updated = dapi.update(*rowId, *values);
		if (!updated) {
			showErrors(updated.errors);
			return;
		}
		refreshWidths();
		std::cout << "Updated " << *rowId << '\n';
	});

	const auto setPassword([&]() {
		if (command.size() < 3 || command[1] != ' ') {
			std::cout << "Use: p <rowid> <password>\n";
			return;
		}
		const std::string rest = command.substr(2);
		const std::size_t gap  = rest.find(' ');
		if (gap == std::string::npos) {
			std::cout << "Use: p <rowid> <password>\n";
			return;
		}
		const std::optional<int> rowId = parseRowId(rest.substr(0, gap));
		if (!rowId) {
			std::cout << "Use: p <rowid> <password>\n";
			return;
		}
		const std::string password = rest.substr(gap + 1);
		if (!rowExists(*rowId)) {
			return;
		}
		const std::string hash    = dapi.createHash(password);
		const CallStatus  stored = dapi.update(*rowId, {{"md5", hash}});
		if (!stored) {
			showErrors(stored.errors);
			return;
		}
		refreshWidths();
		std::cout << "Updated hash for " << *rowId << '\n';
	});

	const auto deleteReminder([&]() {
		if (command.size() < 3 || command[1] != ' ') {
			std::cout << "Use: d <rowid>\n";
			return;
		}
		const std::optional<int> rowId = parseRowId(command.substr(2));
		if (!rowId) {
			std::cout << "Use: d <rowid>\n";
			return;
		}
		if (!rowExists(*rowId)) {
			return;
		}
		const CallStatus removed = dapi.deleteById(*rowId);
		if (!removed) {
			showErrors(removed.errors);
			return;
		}
		refreshWidths();
		std::cout << "Deleted " << *rowId << '\n';
	});

	std::cout << "\n: ";
	std::getline(std::cin, command);
	while (!command.empty() && command[0] != 'q' && command[0] != 'Q') {
		reminders.clear();
		switch (command[0]) {
			case 'l':
			case 'L':
				if (listReminders()) {
					showReminders();
				}
				break;
			case 's':
			case 'S':
				if (searchReminders()) {
					showReminders();
				}
				break;
			case 'a':
			case 'A':
				addReminder();
				break;
			case 'e':
			case 'E':
				editReminder();
				break;
			case 'd':
			case 'D':
				deleteReminder();
				break;
			case 'p':
			case 'P':
				setPassword();
				break;
			default:
				std::cout << "Unknown command. l lists, s searches, a adds, e edits, d deletes, p sets a password hash, q quits\n";
				break;
		}

		std::cout << "\n: ";
		std::getline(std::cin, command);
	}

	return 0;
}
