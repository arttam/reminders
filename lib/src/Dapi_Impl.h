#ifndef USES_DAPI_IMPL_H
#define USES_DAPI_IMPL_H

#include <sqlite3.h>

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "dapi.h"

const std::string GetMexLength{
    "select max(length(rowid)), max(length(name)), max(length(type)), max(length(login)), "
    "max(length(md5)), max(length(hint)), max(length(details)) from reminders"};


using SQLiteDel = std::function<void(sqlite3*)>;
using SQLiteUP  = std::unique_ptr<sqlite3, SQLiteDel>;

class Dapi_Impl {
public:
	Dapi_Impl() noexcept;

	bool init(const char* dbPath);
	bool createReminders();

	std::vector<int> getFieldsMaxLen() const;
	Reminders        select(const std::string& order = {}, std::optional<Filter> filter = std::nullopt) const;

	bool insert(const Reminder& reminder);
	std::string createHash(const std::string& password) const;
	bool checkPassword(int rowId, const std::string& password) const;
	bool update(int rowId, const std::unordered_map<std::string, std::string>& values);
	bool update(const Filter& filter, const std::unordered_map<std::string, std::string>& values);
	bool deleteById(int rowId);
	bool deleteByFilter(const Filter& filter);

	// A copy. Another call may clear the vector, so a reference would race.
	std::vector<std::string> errors() const;
	bool                     valid() const;

private:
	// Public operations start by dropping errors from the previous call.
	void beginCall() const;

	// Returns the canonical spelling, or nullptr after recording an error.
	// SQLite cannot bind a column name, so only these words may enter the SQL.
	const char* allowedColumn(const std::string& name) const;
	const char* allowedOrder(const std::string& name) const;

	bool bindAssignments(const std::unordered_map<std::string, std::string>& values,
	                     std::string&                                        assignments,
	                     std::vector<std::string>&                           bound) const;
	bool bindFilter(const Filter& filter, std::string& sql, std::vector<std::string>& bound) const;
	bool run(const std::string& sql, const std::vector<std::string>& values);

	// Held for the whole of every public call that touches db_ or errors_.
	// Private helpers assume it is already held and do not lock again.
	mutable std::mutex mutex_;

	mutable std::vector<std::string> errors_;

	SQLiteUP db_;
};

#endif
