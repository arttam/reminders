#ifndef USES_DAPI_H
#define USES_DAPI_H

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Reminder.h"

class Dapi_Impl;

using Reminders = std::vector<Reminder>;

// A value compared against one column. The column is checked against a fixed
// list. The value is bound, never pasted into the statement.
enum class Compare { Equal, Like };

struct Filter {
	std::string column;
	Compare     compare{Compare::Like};
	std::string value;
};

class Dapi {
public:
	Dapi() noexcept;
	~Dapi();

	bool init(const char* dbPath = "reminders.db");
	bool createReminders() const;

	// A copy. Another call may clear the vector, so a reference would race.
	std::vector<std::string> errors() const;

	// Convenience
	Reminders getAll() const;

	// Sanity
	bool valid() const;

	std::vector<int> getFieldsMaxLen() const;
	Reminders        select(const std::string& order = {}, std::optional<Filter> filter = std::nullopt) const;

	bool insert(const Reminder& reminder) const;

	// MD5 of password as 32 lowercase hex digits. Does not read the database or errors().
	std::string createHash(const std::string& password) const;

	// True when the row's md5 column equals the MD5 of password, as 32 hex digits.
	// Either hex case matches. A wrong password returns false and leaves errors empty.
	// A negative id or a missing row returns false and records an error.
	bool checkPassword(int rowId, const std::string& password) const;

	bool update(int rowId, const std::unordered_map<std::string, std::string>& values) const;
	bool update(const Filter& filter, const std::unordered_map<std::string, std::string>& values) const;
	bool deleteById(int rowId) const;
	bool deleteByFilter(const Filter& filter) const;

private:
	std::unique_ptr<Dapi_Impl> impl;
};

#endif
