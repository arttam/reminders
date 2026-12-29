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

	CallStatus init(const char* dbPath);
	CallStatus createReminders();

	CallResult<std::vector<int>> getFieldsMaxLen() const;
	CallResult<Reminders>        select(const std::string&   order  = {},
	                                    std::optional<Filter> filter = std::nullopt) const;

	CallStatus insert(const Reminder& reminder);
	std::string createHash(const std::string& password) const;
	CallResult<bool> checkPassword(int rowId, const std::string& password) const;
	CallStatus update(int rowId, const std::unordered_map<std::string, std::string>& values);
	CallStatus update(const Filter& filter, const std::unordered_map<std::string, std::string>& values);
	CallStatus deleteById(int rowId);
	CallStatus deleteByFilter(const Filter& filter);

	bool valid() const;

private:
	// Returns the canonical spelling, or nullptr after recording an error.
	// SQLite cannot bind a column name, so only these words may enter the SQL.
	const char* allowedColumn(const std::string& name, std::vector<std::string>& errors) const;
	const char* allowedOrder(const std::string& name, std::vector<std::string>& errors) const;

	bool bindAssignments(const std::unordered_map<std::string, std::string>& values,
	                     std::string&                                        assignments,
	                     std::vector<std::string>&                           bound,
	                     std::vector<std::string>&                           errors) const;
	bool bindFilter(const Filter&             filter,
	                std::string&              sql,
	                std::vector<std::string>& bound,
	                std::vector<std::string>& errors) const;
	bool run(const std::string& sql, const std::vector<std::string>& values, std::vector<std::string>& errors);

	// Held for the whole of every public call that touches db_.
	// Private helpers assume it is already held and do not lock again.
	mutable std::mutex mutex_;

	SQLiteUP db_;
};

#endif
