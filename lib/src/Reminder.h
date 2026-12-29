#ifndef USES_REMINDER_H
#define USES_REMINDER_H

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

#endif
