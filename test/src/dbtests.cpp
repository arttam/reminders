#include "dapi.h"

#include <algorithm>
#include <filesystem>
#include <format>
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

	Dapi dapi;
	if (!dapi.init(TestDBPath.c_str())) {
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

std::unordered_map<std::string, std::function<int()>> tests{{"smoke_success", success},
                                                            {"smoke_failure", failure},
                                                            {"init_db", initDB},
                                                            {"create_reminders", createReminders},
                                                            {"insert_reminders", insertReminders},
                                                            {"empty_table", emptyTable},
                                                            {"order_rows", orderRows},
                                                            {"filter_rows", filterRows},
                                                            {"update_row", updateRow},
                                                            {"delete_row", deleteRow}};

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
