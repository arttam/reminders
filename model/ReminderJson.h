#ifndef USES_REMINDER_JSON_H
#define USES_REMINDER_JSON_H

#include "Reminder.h"

#include <nlohmann/json.hpp>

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
