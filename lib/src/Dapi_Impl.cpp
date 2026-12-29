#include "Dapi_Impl.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>

const std::string CreateReminders{
    "CREATE TABLE IF NOT EXISTS reminders(name text, type text, login text, md5 text, hint text, details text);"};

namespace {

// Appends one line to dapi.log in the working directory. Its own lock is
// separate from the database lock, so a call made while that lock is held
// cannot deadlock.
void writeLog(const std::string &message)
{
	static std::mutex logMutex;
	std::lock_guard<std::mutex> lock(logMutex);
	std::ofstream out("dapi.log", std::ios::app);
	if (!out) {
		return;
	}
	out << message << '\n';
}

} // namespace

void delSQLite(sqlite3 *pDB)
{
	writeLog("Freeing SQLite3");
	if (pDB) {
		sqlite3_close(pDB);
	}
}

Dapi_Impl::Dapi_Impl() noexcept
    : db_{std::unique_ptr<sqlite3, SQLiteDel>(nullptr, sqlite3_close)}
{
}

bool Dapi_Impl::valid() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return db_ != nullptr;
}

CallStatus Dapi_Impl::init(const char *dbPath)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;

	sqlite3 *db{nullptr};
	if (int rc = sqlite3_open(dbPath, &db); rc) {
		const char *message = db == nullptr ? "unknown error" : sqlite3_errmsg(db);
		status.errors.emplace_back(std::format("Error opening DB {}", message));
		sqlite3_close(db);
		return status;
	}
	db_.reset(db);

	writeLog("Opened DB successfully");
	return status;
}

CallStatus Dapi_Impl::createReminders()
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	run(CreateReminders, {}, status.errors);
	return status;
}

CallResult<std::vector<int>> Dapi_Impl::getFieldsMaxLen() const
{
	std::lock_guard<std::mutex>  lock(mutex_);
	CallResult<std::vector<int>> result;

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
		result.errors.emplace_back(
		    std::format("Failed to get max columns lengths: '{}'", (possibleError == nullptr ? "" : possibleError)));
		if (possibleError != nullptr) {
			sqlite3_free(possibleError);
		}
		return result;
	}

	result.value = std::move(response);
	return result;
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

uint32_t rotateLeft(uint32_t value, uint32_t bits)
{
	return (value << bits) | (value >> (32 - bits));
}

// MD5, RFC 1321. The digest is 32 lowercase hex digits.
std::string md5Hex(const std::string &message)
{
	static constexpr uint32_t shifts[64] = {
	    7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5,  9,  14, 20, 5,  9,
	    14, 20, 5,  9,  14, 20, 5,  9,  14, 20, 4,  11, 16, 23, 4,  11, 16, 23, 4,  11, 16, 23,
	    4,  11, 16, 23, 6,  10, 15, 21, 6,  10, 15, 21, 6,  10, 15, 21, 6,  10, 15, 21};
	static constexpr uint32_t constants[64] = {
	    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
	    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
	    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
	    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
	    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
	    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

	const uint64_t       bitLength = static_cast<uint64_t>(message.size()) * 8;
	std::vector<uint8_t> padded(message.begin(), message.end());
	padded.emplace_back(0x80);
	while (padded.size() % 64 != 56) {
		padded.emplace_back(0);
	}
	for (int byte = 0; byte < 8; ++byte) {
		padded.emplace_back(static_cast<uint8_t>((bitLength >> (8 * byte)) & 0xff));
	}

	uint32_t a0 = 0x67452301;
	uint32_t b0 = 0xefcdab89;
	uint32_t c0 = 0x98badcfe;
	uint32_t d0 = 0x10325476;

	for (std::size_t offset = 0; offset < padded.size(); offset += 64) {
		uint32_t words[16];
		for (int index = 0; index < 16; ++index) {
			const uint8_t *p = padded.data() + offset + static_cast<std::size_t>(index) * 4;
			words[index]     = uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
		}

		uint32_t a = a0;
		uint32_t b = b0;
		uint32_t c = c0;
		uint32_t d = d0;
		for (int index = 0; index < 64; ++index) {
			uint32_t f = 0;
			int      g = 0;
			if (index < 16) {
				f = (b & c) | (~b & d);
				g = index;
			}
			else if (index < 32) {
				f = (d & b) | (~d & c);
				g = (5 * index + 1) % 16;
			}
			else if (index < 48) {
				f = b ^ c ^ d;
				g = (3 * index + 5) % 16;
			}
			else {
				f = c ^ (b | ~d);
				g = (7 * index) % 16;
			}
			f += a + constants[index] + words[g];
			a = d;
			d = c;
			c = b;
			b += rotateLeft(f, shifts[index]);
		}
		a0 += a;
		b0 += b;
		c0 += c;
		d0 += d;
	}

	static constexpr char hex[] = "0123456789abcdef";
	const uint32_t        state[4]{a0, b0, c0, d0};
	std::string           digest(32, '0');
	for (int word = 0; word < 4; ++word) {
		for (int byte = 0; byte < 4; ++byte) {
			const auto value = static_cast<uint8_t>(state[word] >> (8 * byte));
			const int  pos   = (word * 4 + byte) * 2;
			digest[static_cast<std::size_t>(pos)]     = hex[value >> 4];
			digest[static_cast<std::size_t>(pos + 1)] = hex[value & 0x0f];
		}
	}
	return digest;
}

} // namespace

const char *Dapi_Impl::allowedColumn(const std::string &name, std::vector<std::string> &errors) const
{
	static const char *columns[]{"name", "type", "login", "md5", "hint", "details"};
	const auto         found = std::ranges::find_if(columns, [&](const char *column) { return name == column; });
	if (found == std::end(columns)) {
		errors.emplace_back(std::format("Unknown column '{}'", name));
		return nullptr;
	}
	return *found;
}

const char *Dapi_Impl::allowedOrder(const std::string &name, std::vector<std::string> &errors) const
{
	if (name == "rowid") {
		return "rowid";
	}
	return allowedColumn(name, errors);
}

bool Dapi_Impl::bindAssignments(const std::unordered_map<std::string, std::string> &values,
                                std::string                                       &assignments,
                                std::vector<std::string>                          &bound,
                                std::vector<std::string>                          &errors) const
{
	for (const auto &[field, value] : values) {
		const char *column = allowedColumn(field, errors);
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

bool Dapi_Impl::bindFilter(const Filter             &filter,
                           std::string              &sql,
                           std::vector<std::string> &bound,
                           std::vector<std::string> &errors) const
{
	const char *column = allowedColumn(filter.column, errors);
	if (column == nullptr) {
		return false;
	}
	const char *compare = filter.compare == Compare::Equal ? "=" : "like";
	sql += std::format(" where {} {} ?", column, compare);
	bound.emplace_back(filter.value);
	return true;
}

bool Dapi_Impl::run(const std::string &sql, const std::vector<std::string> &values, std::vector<std::string> &errors)
{
	StmtPtr stmt = prepareStatement(db_.get(), sql, values, errors);
	if (!stmt) {
		return false;
	}
	if (int rc = sqlite3_step(stmt.get()); rc != SQLITE_DONE) {
		errors.emplace_back(std::format("Failed to execute statement: '{}'", sqlite3_errmsg(db_.get())));
		return false;
	}
	return true;
}

CallResult<Reminders> Dapi_Impl::select(const std::string &order, std::optional<Filter> filter) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallResult<Reminders>       result;

	const char *orderBy = order.empty() ? "rowid" : allowedOrder(order, result.errors);
	if (orderBy == nullptr) {
		return result;
	}

	std::string              sql{"select rowid, * from reminders"};
	std::vector<std::string> bound;
	if (filter.has_value() && !bindFilter(*filter, sql, bound, result.errors)) {
		return result;
	}
	sql += std::format(" order by {}", orderBy);

	StmtPtr stmt = prepareStatement(db_.get(), sql, bound, result.errors);
	if (!stmt) {
		return result;
	}

	int rc{SQLITE_ROW};
	while ((rc = sqlite3_step(stmt.get())) == SQLITE_ROW) {
		Reminder reminder;
		reminder.id      = sqlite3_column_int(stmt.get(), static_cast<int>(ReminderField::ID));
		reminder.name    = columnText(stmt.get(), static_cast<int>(ReminderField::NAME));
		reminder.type    = columnText(stmt.get(), static_cast<int>(ReminderField::TYPE));
		reminder.login   = columnText(stmt.get(), static_cast<int>(ReminderField::LOGIN));
		reminder.md5     = columnText(stmt.get(), static_cast<int>(ReminderField::MD5));
		reminder.hint    = columnText(stmt.get(), static_cast<int>(ReminderField::HINT));
		reminder.details = columnText(stmt.get(), static_cast<int>(ReminderField::DETAILS));
		result.value.emplace_back(std::move(reminder));
	}
	if (rc != SQLITE_DONE) {
		result.errors.emplace_back(std::format("Failed to get records: '{}'", sqlite3_errmsg(db_.get())));
		result.value.clear();
	}
	return result;
}

CallStatus Dapi_Impl::insert(const Reminder &reminder)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	run("insert into reminders(name, type, login, md5, hint, details) values(?, ?, ?, ?, ?, ?)",
	    {reminder.name, reminder.type, reminder.login, reminder.md5, reminder.hint, reminder.details}, status.errors);
	return status;
}

CallStatus Dapi_Impl::update(int rowId, const std::unordered_map<std::string, std::string> &values)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	if (rowId < 0 || values.empty()) {
		status.errors.emplace_back("Wrong update parameters, cannot proceed");
		return status;
	}

	std::string              assignments;
	std::vector<std::string> bound;
	if (!bindAssignments(values, assignments, bound, status.errors)) {
		return status;
	}
	bound.emplace_back(std::to_string(rowId));
	run(std::format("update reminders set {} where rowid = ?", assignments), bound, status.errors);
	return status;
}

CallStatus Dapi_Impl::update(const Filter &filter, const std::unordered_map<std::string, std::string> &values)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	if (values.empty()) {
		status.errors.emplace_back("Wrong update parameters, cannot proceed");
		return status;
	}

	std::string              assignments;
	std::vector<std::string> bound;
	if (!bindAssignments(values, assignments, bound, status.errors)) {
		return status;
	}
	std::string sql = std::format("update reminders set {}", assignments);
	if (!bindFilter(filter, sql, bound, status.errors)) {
		return status;
	}
	run(sql, bound, status.errors);
	return status;
}

std::string Dapi_Impl::createHash(const std::string &password) const
{
	return md5Hex(password);
}

CallResult<bool> Dapi_Impl::checkPassword(int rowId, const std::string &password) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallResult<bool>            result;
	if (rowId < 0) {
		result.errors.emplace_back("Wrong check parameters, cannot proceed");
		return result;
	}

	StmtPtr stmt = prepareStatement(db_.get(), "select md5 from reminders where rowid = ?", {std::to_string(rowId)},
	                                result.errors);
	if (!stmt) {
		return result;
	}

	const int rc = sqlite3_step(stmt.get());
	if (rc == SQLITE_DONE) {
		result.errors.emplace_back(std::format("No row {}", rowId));
		return result;
	}
	if (rc != SQLITE_ROW) {
		result.errors.emplace_back(std::format("Failed to read password hash: '{}'", sqlite3_errmsg(db_.get())));
		return result;
	}

	const std::string stored = columnText(stmt.get(), 0);
	const std::string hashed = createHash(password);
	result.value = std::ranges::equal(stored, hashed, [](unsigned char left, unsigned char right) {
		return std::tolower(left) == std::tolower(right);
	});
	return result;
}

CallStatus Dapi_Impl::deleteById(int rowId)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	run("delete from reminders where rowid = ?", {std::to_string(rowId)}, status.errors);
	return status;
}

CallStatus Dapi_Impl::deleteByFilter(const Filter &filter)
{
	std::lock_guard<std::mutex> lock(mutex_);
	CallStatus                  status;
	std::string                 sql{"delete from reminders"};
	std::vector<std::string>    bound;
	if (!bindFilter(filter, sql, bound, status.errors)) {
		return status;
	}
	run(sql, bound, status.errors);
	return status;
}
