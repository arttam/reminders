#include "Dapi_Impl.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <iterator>

const std::string CreateReminders{
    "CREATE TABLE IF NOT EXISTS reminders(name text, type text, login text, md5 text, hint text, details text);"};

void delSQLite(sqlite3 *pDB)
{
	std::cout << "Freeing SQLite3" << std::endl;
	if (pDB) {
		sqlite3_close(pDB);
	}
}

Dapi_Impl::Dapi_Impl() noexcept
    : db_{std::unique_ptr<sqlite3, SQLiteDel>(nullptr, sqlite3_close)}
{
}

const std::vector<std::string> &Dapi_Impl::errors() const
{
	return errors_;
}

bool Dapi_Impl::valid() const
{
	return db_ != nullptr;
}

void Dapi_Impl::beginCall() const
{
	errors_.clear();
}

bool Dapi_Impl::init(const char *dbPath)
{
	beginCall();

	sqlite3 *db{nullptr};
	if (int rc = sqlite3_open(dbPath, &db); rc) {
		const char *message = db == nullptr ? "unknown error" : sqlite3_errmsg(db);
		errors_.emplace_back(std::format("Error opening DB {}", message));
		sqlite3_close(db);
		return false;
	}
	db_.reset(db);

	std::cout << "Opened DB succeessfully" << std::endl;
	return true;
}

bool Dapi_Impl::createReminders()
{
	beginCall();
	return run(CreateReminders, {});
}

std::vector<int> Dapi_Impl::getFieldsMaxLen() const
{
	beginCall();

	std::vector<int> response;
	char            *possibleError{nullptr};

	if (int rc = sqlite3_exec(
	        db_.get(),
	        GetMexLength.c_str(),
	        [](void *pToVector, int columnCount, char **columnValues, char **columntNames) {
		        std::vector<int> *pResponse = reinterpret_cast<std::vector<int> *>(pToVector);
		        // max(length(...)) is SQL NULL when every value in that column is NULL.
		        // A zero count must not form a pointer range from a null columnValues.
		        if (columnCount > 0) {
			        std::ranges::transform(columnValues, columnValues + columnCount, std::back_inserter(*pResponse),
			                               [](const char *value) { return value == nullptr ? 0 : std::stoi(value); });
		        }

		        return 0;
	        },
	        &response,
	        &possibleError);
	    rc != SQLITE_OK) {
		errors_.emplace_back(
		    std::format("Failed to get max columns lengths: '{}'", (possibleError == nullptr ? "" : possibleError)));
		if (possibleError != nullptr) {
			sqlite3_free(possibleError);
		}
		return std::vector<int>{};
	}

	return response;
}

namespace {

struct FinalizeStmt {
	void operator()(sqlite3_stmt *stmt) const noexcept
	{
		sqlite3_finalize(stmt);
	}
};

using StmtPtr = std::unique_ptr<sqlite3_stmt, FinalizeStmt>;

StmtPtr prepareStatement(sqlite3                         *db,
                         const std::string               &sql,
                         const std::vector<std::string>  &values,
                         std::vector<std::string>        &errors)
{
	sqlite3_stmt *raw{nullptr};
	if (sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK) {
		errors.emplace_back(std::format("Failed to prepare statement: '{}'", sqlite3_errmsg(db)));
		return StmtPtr{};
	}

	StmtPtr stmt{raw};
	for (int index = 0; index < static_cast<int>(values.size()); ++index) {
		if (sqlite3_bind_text(stmt.get(), index + 1, values[index].c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK) {
			errors.emplace_back(
			    std::format("Failed to bind parameter {}: '{}'", index + 1, sqlite3_errmsg(db)));
			return StmtPtr{};
		}
	}
	return stmt;
}

std::string columnText(sqlite3_stmt *stmt, int column)
{
	const unsigned char *text = sqlite3_column_text(stmt, column);
	return text == nullptr ? std::string{} : reinterpret_cast<const char *>(text);
}

} // namespace

const char *Dapi_Impl::allowedColumn(const std::string &name) const
{
	static const char *columns[]{"name", "type", "login", "md5", "hint", "details"};
	const auto         found = std::ranges::find_if(columns, [&](const char *column) { return name == column; });
	if (found == std::end(columns)) {
		errors_.emplace_back(std::format("Unknown column '{}'", name));
		return nullptr;
	}
	return *found;
}

const char *Dapi_Impl::allowedOrder(const std::string &name) const
{
	if (name == "rowid") {
		return "rowid";
	}
	return allowedColumn(name);
}

bool Dapi_Impl::bindAssignments(const std::unordered_map<std::string, std::string> &values,
                                std::string                                       &assignments,
                                std::vector<std::string>                          &bound) const
{
	for (const auto &[field, value] : values) {
		const char *column = allowedColumn(field);
		if (column == nullptr) {
			return false;
		}
		if (!assignments.empty()) {
			assignments += ", ";
		}
		assignments += std::format("{} = ?", column);
		bound.emplace_back(value);
	}
	return true;
}

bool Dapi_Impl::bindFilter(const Filter &filter, std::string &sql, std::vector<std::string> &bound) const
{
	const char *column = allowedColumn(filter.column);
	if (column == nullptr) {
		return false;
	}
	const char *compare = filter.compare == Compare::Equal ? "=" : "like";
	sql += std::format(" where {} {} ?", column, compare);
	bound.emplace_back(filter.value);
	return true;
}

bool Dapi_Impl::run(const std::string &sql, const std::vector<std::string> &values)
{
	StmtPtr stmt = prepareStatement(db_.get(), sql, values, errors_);
	if (!stmt) {
		return false;
	}
	if (int rc = sqlite3_step(stmt.get()); rc != SQLITE_DONE) {
		errors_.emplace_back(std::format("Failed to execute statement: '{}'", sqlite3_errmsg(db_.get())));
		return false;
	}
	return true;
}

Reminders Dapi_Impl::select(const std::string &order, std::optional<Filter> filter) const
{
	beginCall();

	const char *orderBy = order.empty() ? "rowid" : allowedOrder(order);
	if (orderBy == nullptr) {
		return Reminders{};
	}

	std::string              sql{"select rowid, * from reminders"};
	std::vector<std::string> bound;
	if (filter.has_value() && !bindFilter(*filter, sql, bound)) {
		return Reminders{};
	}
	sql += std::format(" order by {}", orderBy);

	StmtPtr stmt = prepareStatement(db_.get(), sql, bound, errors_);
	if (!stmt) {
		return Reminders{};
	}

	Reminders response;
	int       rc{SQLITE_ROW};
	while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
		Reminder reminder;
		reminder.id      = sqlite3_column_int(stmt.get(), static_cast<int>(ReminderField::ID));
		reminder.name    = columnText(stmt.get(), static_cast<int>(ReminderField::NAME));
		reminder.type    = columnText(stmt.get(), static_cast<int>(ReminderField::TYPE));
		reminder.login   = columnText(stmt.get(), static_cast<int>(ReminderField::LOGIN));
		reminder.md5     = columnText(stmt.get(), static_cast<int>(ReminderField::MD5));
		reminder.hint    = columnText(stmt.get(), static_cast<int>(ReminderField::HINT));
		reminder.details = columnText(stmt.get(), static_cast<int>(ReminderField::DETAILS));
		response.emplace_back(std::move(reminder));
	}
	if (rc != SQLITE_DONE) {
		errors_.emplace_back(std::format("Failed to get records: '{}'", sqlite3_errmsg(db_.get())));
		return Reminders{};
	}
	return response;
}

bool Dapi_Impl::insert(const Reminder &reminder)
{
	beginCall();
	return run("insert into reminders(name, type, login, md5, hint, details) values(?, ?, ?, ?, ?, ?)",
	           {reminder.name, reminder.type, reminder.login, reminder.md5, reminder.hint, reminder.details});
}

bool Dapi_Impl::update(int rowId, const std::unordered_map<std::string, std::string> &values)
{
	beginCall();
	if (rowId < 0 || values.empty()) {
		errors_.emplace_back("Wrong update parameters, cannot proceed");
		return false;
	}

	std::string              assignments;
	std::vector<std::string> bound;
	if (!bindAssignments(values, assignments, bound)) {
		return false;
	}
	bound.emplace_back(std::to_string(rowId));
	return run(std::format("update reminders set {} where rowid = ?", assignments), bound);
}

bool Dapi_Impl::update(const Filter &filter, const std::unordered_map<std::string, std::string> &values)
{
	beginCall();
	if (values.empty()) {
		errors_.emplace_back("Wrong update parameters, cannot proceed");
		return false;
	}

	std::string              assignments;
	std::vector<std::string> bound;
	if (!bindAssignments(values, assignments, bound)) {
		return false;
	}
	std::string sql = std::format("update reminders set {}", assignments);
	if (!bindFilter(filter, sql, bound)) {
		return false;
	}
	return run(sql, bound);
}

bool Dapi_Impl::deleteById(int rowId)
{
	beginCall();
	return run("delete from reminders where rowid = ?", {std::to_string(rowId)});
}

bool Dapi_Impl::deleteByFilter(const Filter &filter)
{
	beginCall();
	std::string              sql{"delete from reminders"};
	std::vector<std::string> bound;
	if (!bindFilter(filter, sql, bound)) {
		return false;
	}
	return run(sql, bound);
}
