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

// Outcome of one call. The errors belong to that call, not to the Dapi object.
struct CallStatus {
	std::vector<std::string> errors;

	bool ok() const { return errors.empty(); }
	explicit operator bool() const { return ok(); }
};

template <typename T>
struct CallResult {
	T                        value{};
	std::vector<std::string> errors;

	bool ok() const { return errors.empty(); }
	explicit operator bool() const { return ok(); }
};

class Dapi {
public:
	Dapi() noexcept;
	~Dapi();

	CallStatus init(const char* dbPath = "reminders.db");
	CallStatus createReminders() const;

	// Convenience
	CallResult<Reminders> getAll() const;

	// Sanity
	bool valid() const;

	CallResult<std::vector<int>> getFieldsMaxLen() const;
	CallResult<Reminders>        select(const std::string&   order  = {},
	                                    std::optional<Filter> filter = std::nullopt) const;

	CallStatus insert(const Reminder& reminder) const;

	// MD5 of password as 32 lowercase hex digits. Does not use the database.
	std::string createHash(const std::string& password) const;

	// value is true when the stored hash matches. ok() is false when the check
	// could not run: a negative id, a missing row, or a database error.
	// A wrong password is ok() with value false.
	CallResult<bool> checkPassword(int rowId, const std::string& password) const;

	CallStatus update(int rowId, const std::unordered_map<std::string, std::string>& values) const;
	CallStatus update(const Filter& filter, const std::unordered_map<std::string, std::string>& values) const;
	CallStatus deleteById(int rowId) const;
	CallStatus deleteByFilter(const Filter& filter) const;

private:
	std::unique_ptr<Dapi_Impl> impl;
};

#endif
