#include "dapi.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <thread>
#include <functional>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

const std::string     TestDBPath{"/tmp/testdb"};
std::vector<Reminder> reminders{
    {-1, "Test One", "Test", "test.one@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Two", "Test", "test.two@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Three", "Test", "test.three@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Four", "Test", "test.four@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Five", "Test", "test.five@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Five", "Test", "test.five@cmake.test", "MD5", "Some hint", "Test One description"},
    {-1, "Test Five", "Test", "test.five@cmake.test", "MD5", "Some hint", "Test One description"}};

int success()
{
	return 0;
}

int failure()
{
	return 1;
}

int initDB()
{
	if (std::filesystem::exists(TestDBPath)) {
		std::filesystem::remove(TestDBPath);
	}

	const std::filesystem::path logPath{"dapi.log"};
	std::filesystem::remove(logPath);

	Dapi dapi;
	if (!dapi.init(TestDBPath.c_str())) {
		return 1;
	}

	std::ifstream log(logPath);
	const std::string contents((std::istreambuf_iterator<char>(log)), {});
	if (contents.find("Opened DB succeessfully") == std::string::npos) {
		std::cerr << "dapi.log is missing the open message\n";
		return 1;
	}
	return 0;
}

int createReminders()
{
	Dapi dapi;
	if (!dapi.init(TestDBPath.c_str())) {
		return 1;
	}
	return dapi.createReminders() ? 0 : 1;
}

int insertReminders()
{
	Dapi dapi;
	if (!dapi.init(TestDBPath.c_str())) {
		return 1;
	}

	if (!std::ranges::all_of(reminders, [&](const Reminder& reminder) { return dapi.insert(reminder); })) {
		return 1;
	}
	return 0;
}

int fail(const Dapi& dapi, const std::string& message)
{
	std::cerr << message << '\n';
	for (const std::string& error : dapi.errors()) {
		std::cerr << error << '\n';
	}
	return 1;
}

int openFresh(const std::string& path, Dapi& dapi)
{
	std::filesystem::remove(path);
	if (!dapi.init(path.c_str()) || !dapi.createReminders()) {
		return fail(dapi, std::format("setup failed for {}", path));
	}
	return 0;
}

int emptyTable()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-empty", dapi); rc != 0) {
		return rc;
	}

	const std::vector<int> widths = dapi.getFieldsMaxLen();
	if (widths.size() != 7) {
		return fail(dapi, std::format("expected 7 widths, got {}", widths.size()));
	}
	if (const auto nonzero = std::ranges::find_if(widths, [](const int width) { return width != 0; });
	    nonzero != widths.end()) {
		return fail(dapi, std::format("empty column width was {}", *nonzero));
	}
	if (!dapi.getAll().empty() || !dapi.errors().empty()) {
		return fail(dapi, "empty table did not select cleanly");
	}
	return 0;
}

int orderRows()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-order", dapi); rc != 0) {
		return rc;
	}

	const std::vector<Reminder> rows{
	    {-1, "Charlie", "Work", "c@t", "m", "h", "d"},
	    {-1, "Alice", "Home", "a@t", "m", "h", "d"},
	    {-1, "Bob", "Home", "b@t", "m", "h", "d"},
	};
	if (!std::ranges::all_of(rows, [&](const Reminder& reminder) { return dapi.insert(reminder); })) {
		return fail(dapi, "insert failed");
	}

	const Reminders byName = dapi.select("name");
	if (byName.size() != 3 || byName[0].name != "Alice" || byName[1].name != "Bob" || byName[2].name != "Charlie") {
		return fail(dapi, "rows were not ordered by name");
	}

	const Reminders byType = dapi.select("type");
	if (byType.size() != 3 || byType[0].type != "Home" || byType[1].type != "Home" || byType[2].type != "Work") {
		return fail(dapi, "rows were not ordered by type");
	}
	return dapi.errors().empty() ? 0 : fail(dapi, "order select reported an error");
}

int filterRows()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-filter", dapi); rc != 0) {
		return rc;
	}
	if (!dapi.insert({-1, "O'Brien", "Home", "o@t", "m", "h", "d"}) ||
	    !dapi.insert({-1, "Alice", "Work", "a@t", "m", "h", "d"})) {
		return fail(dapi, "insert failed");
	}

	const Reminders exact = dapi.select({}, Filter{"name", Compare::Equal, "O'Brien"});
	if (exact.size() != 1 || exact[0].name != "O'Brien") {
		return fail(dapi, "equal filter missed O'Brien");
	}

	const Reminders like = dapi.select({}, Filter{"name", Compare::Like, "%Brien"});
	if (like.size() != 1 || like[0].name != "O'Brien") {
		return fail(dapi, "like filter missed O'Brien");
	}

	const Reminders home = dapi.select({}, Filter{"type", Compare::Equal, "Home"});
	if (home.size() != 1 || home[0].type != "Home") {
		return fail(dapi, "type filter missed Home");
	}

	const Reminders none = dapi.select({}, Filter{"name", Compare::Equal, "missing"});
	if (!none.empty() || !dapi.errors().empty()) {
		return fail(dapi, "missing name should be an empty result");
	}
	return 0;
}

int updateRow()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-update", dapi); rc != 0) {
		return rc;
	}
	if (!dapi.insert({-1, "Alpha", "Home", "a@t", "m", "old", "d"})) {
		return fail(dapi, "insert failed");
	}

	const Reminders before = dapi.getAll();
	if (before.size() != 1) {
		return fail(dapi, "expected one row before update");
	}
	if (!dapi.update(before[0].id, {{"hint", "new'hint"}, {"type", "Work"}})) {
		return fail(dapi, "update failed");
	}

	const Reminders after = dapi.select({}, Filter{"hint", Compare::Equal, "new'hint"});
	if (after.size() != 1 || after[0].type != "Work" || after[0].name != "Alpha") {
		return fail(dapi, "updated row did not match");
	}
	return 0;
}

int deleteRow()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-delete", dapi); rc != 0) {
		return rc;
	}
	if (!dapi.insert({-1, "Alpha", "Home", "a@t", "m", "h", "d"}) ||
	    !dapi.insert({-1, "Beta", "Work", "b@t", "m", "h", "d"})) {
		return fail(dapi, "insert failed");
	}

	const Reminders before = dapi.getAll();
	if (before.size() != 2) {
		return fail(dapi, "expected two rows before delete");
	}
	const int alphaId = before[0].name == "Alpha" ? before[0].id : before[1].id;
	if (!dapi.deleteById(alphaId)) {
		return fail(dapi, "delete failed");
	}

	const Reminders after = dapi.getAll();
	if (after.size() != 1 || after[0].name != "Beta" || !dapi.errors().empty()) {
		return fail(dapi, "Beta should be the only remaining row");
	}
	return 0;
}

int checkPassword()
{
	// RFC 1321: MD5("abc") and MD5(""). Hashing does not need an open database.
	const std::string abcHash{"900150983cd24fb0d6963f7d28e17f72"};
	const std::string emptyHash{"d41d8cd98f00b204e9800998ecf8427e"};
	Dapi              bare;
	if (bare.createHash("abc") != abcHash || bare.createHash("") != emptyHash || !bare.errors().empty()) {
		return fail(bare, "createHash did not match RFC 1321");
	}

	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-check", dapi); rc != 0) {
		return rc;
	}
	if (!dapi.insert({-1, "Alpha", "Home", "a@t", abcHash, "h", "d"}) ||
	    !dapi.insert({-1, "Beta", "Work", "b@t", emptyHash, "h", "d"})) {
		return fail(dapi, "insert failed");
	}

	const Reminders rows = dapi.getAll();
	const auto      alpha = std::ranges::find_if(rows, [](const Reminder& reminder) { return reminder.name == "Alpha"; });
	const auto      beta  = std::ranges::find_if(rows, [](const Reminder& reminder) { return reminder.name == "Beta"; });
	if (alpha == rows.end() || beta == rows.end()) {
		return fail(dapi, "inserted rows were not found");
	}

	if (dapi.checkPassword(-1, "abc") || dapi.errors().size() != 1) {
		return fail(dapi, "negative id should fail");
	}
	if (dapi.createHash("abc") != abcHash || dapi.errors().size() != 1) {
		return fail(dapi, "createHash should leave the previous error in place");
	}
	if (!dapi.checkPassword(alpha->id, "abc") || !dapi.errors().empty()) {
		return fail(dapi, "abc should match Alpha");
	}
	if (dapi.checkPassword(alpha->id, "ABC") || !dapi.errors().empty()) {
		return fail(dapi, "password check is case sensitive");
	}
	if (dapi.checkPassword(alpha->id, "") || !dapi.errors().empty()) {
		return fail(dapi, "empty password should not match Alpha");
	}
	if (!dapi.checkPassword(beta->id, "") || !dapi.errors().empty()) {
		return fail(dapi, "empty password should match Beta");
	}
	if (dapi.checkPassword(beta->id, "abc") || !dapi.errors().empty()) {
		return fail(dapi, "abc should not match Beta");
	}

	if (!dapi.update(alpha->id, {{"md5", "900150983CD24FB0D6963F7D28E17F72"}})) {
		return fail(dapi, "update failed");
	}
	if (!dapi.checkPassword(alpha->id, "abc") || !dapi.errors().empty()) {
		return fail(dapi, "uppercase stored hash should match");
	}

	if (!dapi.update(alpha->id, {{"md5", dapi.createHash("other secret")}}) ||
	    !dapi.checkPassword(alpha->id, "other secret") || dapi.checkPassword(alpha->id, "abc") ||
	    !dapi.errors().empty()) {
		return fail(dapi, "replaced hash should match only the new password");
	}

	if (dapi.checkPassword(9999, "abc") || dapi.errors().empty()) {
		return fail(dapi, "missing row should be an error");
	}
	return 0;
}

int concurrentInserts()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-threads", dapi); rc != 0) {
		return rc;
	}

	constexpr int     perThread = 20;
	std::atomic<int>  failures{0};
	const auto        insertSome = [&](const char* name) {
		for (int i = 0; i < perThread; ++i) {
			if (!dapi.insert({-1, name, "T", "l", "", "h", "d"})) {
				failures.fetch_add(1);
			}
		}
	};
	std::thread first(insertSome, "One");
	std::thread second(insertSome, "Two");
	first.join();
	second.join();

	if (failures != 0) {
		return fail(dapi, std::format("{} inserts failed", failures.load()));
	}
	const Reminders rows = dapi.getAll();
	if (rows.size() != perThread * 2 || !dapi.errors().empty()) {
		return fail(dapi, std::format("expected {} rows, got {}", perThread * 2, rows.size()));
	}
	return 0;
}

int reminderJson()
{
	const Reminder withPassword{17, "CWJobs", "Work", "gmailWork", "not-the-hash", "JobsHint", "CWJobs Recruitment"};
	const nlohmann::json with = withPassword;
	const nlohmann::json expected{{"id", 17},
	                              {"name", "CWJobs"},
	                              {"type", "Work"},
	                              {"login", "gmailWork"},
	                              {"hasPassword", true},
	                              {"hint", "JobsHint"},
	                              {"details", "CWJobs Recruitment"}};
	if (with != expected || with.contains("md5")) {
		std::cerr << with.dump() << '\n';
		return 1;
	}

	const Reminder       without{18, "GoDaddy", "Home", "123", "", "DaddysHint", "domain"};
	const nlohmann::json empty = without;
	if (empty.at("hasPassword") != false || empty.contains("md5") || empty.at("name") != "GoDaddy") {
		std::cerr << empty.dump() << '\n';
		return 1;
	}
	return 0;
}

std::unordered_map<std::string, std::function<int()>> tests{{"smoke_success", success},
                                                            {"smoke_failure", failure},
                                                            {"init_db", initDB},
                                                            {"create_reminders", createReminders},
                                                            {"insert_reminders", insertReminders},
                                                            {"empty_table", emptyTable},
                                                            {"order_rows", orderRows},
                                                            {"filter_rows", filterRows},
                                                            {"update_row", updateRow},
                                                            {"delete_row", deleteRow},
                                                            {"check_password", checkPassword},
                                                            {"concurrent_inserts", concurrentInserts},
                                                            {"reminder_json", reminderJson}};

int main(int argc, char** argv)
{
	// Go throught needed tests and run them
	if (argc < 2) {
		std::cerr << "No test argument provided\n";
		return 1;
	}

	if (const auto fPtr = tests.find(argv[1]); fPtr == tests.end()) {
		std::cerr << std::format("test {} was not found\n", argv[1]);
		return 1;
	}
	else {
		return fPtr->second();
	}
}
