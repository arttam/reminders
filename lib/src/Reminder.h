#ifndef USES_REMINDER_H
#define USES_REMINDER_H

#include <nlohmann/json.hpp>

#include <string>

struct Reminder {
	int         id;
	std::string name;
	std::string type;
	std::string login;
	std::string md5;
	std::string hint;
	std::string details;
};
enum class ReminderField { ID, NAME, TYPE, LOGIN, MD5, HINT, DETAILS };

// Handwritten because the JSON field is hasPassword, not the stored md5.
inline void to_json(nlohmann::json& out, const Reminder& reminder)
{
	out = nlohmann::json{{"id", reminder.id},
	                     {"name", reminder.name},
	                     {"type", reminder.type},
	                     {"login", reminder.login},
	                     {"hasPassword", !reminder.md5.empty()},
	                     {"hint", reminder.hint},
	                     {"details", reminder.details}};
}

#endif
