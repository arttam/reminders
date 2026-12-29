#include "dapi.h"

#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

void showNewErrors(const Dapi& dapi, std::size_t errorsBefore)
{
	const auto& errors = dapi.errors();
	for (std::size_t i = errorsBefore; i < errors.size(); ++i) {
		std::cerr << errors[i] << '\n';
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

} // namespace

int main(int argc, char** argv)
{
	std::filesystem::path dbPath(argv[0]);
	dbPath.replace_filename("reminders.db");

	Dapi dapi;
	if (!dapi.init(dbPath.c_str())) {
		std::cerr << "Failed to open " << dbPath << '\n';
		return 1;
	}

	const std::vector<int> fieldMaxLen = dapi.getFieldsMaxLen();
	if (fieldMaxLen.size() < 7) {
		std::cerr << "Could not read column widths from " << dbPath << '\n';
		showNewErrors(dapi, 0);
		return 1;
	}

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
		const std::size_t errorsBefore = dapi.errors().size();
		if (command.size() == 1) {
			reminders = dapi.getAll();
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
			reminders = dapi.select(order);
		}
		showNewErrors(dapi, errorsBefore);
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
		const std::size_t errorsBefore = dapi.errors().size();
		reminders                       = dapi.select({}, *filter);
		showNewErrors(dapi, errorsBefore);
		return true;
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
			default:
				std::cout << "Unknown command. l[n|t|l] lists, s[n|l|t] searches, q quits\n";
				break;
		}

		std::cout << "\n: ";
		std::getline(std::cin, command);
	}

	return 0;
}
