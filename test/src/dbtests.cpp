#include "dapi.h"
#include "ReminderJson.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <format>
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

int fail(const std::vector<std::string>& errors, const std::string& message);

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

	Dapi             dapi;
	const CallStatus opened = dapi.init(TestDBPath.c_str());
	if (!opened) {
		return fail(opened.errors, "init failed");
	}

	if (!std::filesystem::exists(logPath) || std::filesystem::file_size(logPath) == 0) {
		std::cerr << "dapi.log was not written\n";
		return 1;
	}
	return 0;
}

int createReminders()
{
	Dapi             dapi;
	const CallStatus opened = dapi.init(TestDBPath.c_str());
	if (!opened) {
		return fail(opened.errors, "init failed");
	}
	const CallStatus created = dapi.createReminders();
	return created ? 0 : fail(created.errors, "create failed");
}

int insertReminders()
{
	Dapi             dapi;
	const CallStatus opened = dapi.init(TestDBPath.c_str());
	if (!opened) {
		return fail(opened.errors, "init failed");
	}

	CallStatus inserted;
	if (!std::ranges::all_of(reminders, [&](const Reminder& reminder) {
		    inserted = dapi.insert(reminder);
		    return inserted.ok();
	    })) {
		return fail(inserted.errors, "insert failed");
	}
	return 0;
}

int fail(const std::vector<std::string>& errors, const std::string& message)
{
	std::cerr << message << '\n';
	for (const std::string& error : errors) {
		std::cerr << error << '\n';
	}
	return 1;
}

int openFresh(const std::string& path, Dapi& dapi)
{
	std::filesystem::remove(path);
	const CallStatus opened = dapi.init(path.c_str());
	if (!opened) {
		return fail(opened.errors, std::format("setup failed for {}", path));
	}
	const CallStatus created = dapi.createReminders();
	if (!created) {
		return fail(created.errors, std::format("setup failed for {}", path));
	}
	return 0;
}

int emptyTable()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-empty", dapi); rc != 0) {
		return rc;
	}

	const auto widths = dapi.getFieldsMaxLen();
	if (!widths || widths.value.size() != 7) {
		return fail(widths.errors, std::format("expected 7 widths, got {}", widths.value.size()));
	}
	if (const auto nonzero = std::ranges::find_if(widths.value, [](const int width) { return width != 0; });
	    nonzero != widths.value.end()) {
		return fail(widths.errors, std::format("empty column width was {}", *nonzero));
	}
	const auto listed = dapi.getAll();
	if (!listed || !listed.value.empty()) {
		return fail(listed.errors, "empty table did not select cleanly");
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
	CallStatus inserted;
	if (!std::ranges::all_of(rows, [&](const Reminder& reminder) {
		    inserted = dapi.insert(reminder);
		    return inserted.ok();
	    })) {
		return fail(inserted.errors, "insert failed");
	}

	const auto byName = dapi.select("name");
	if (!byName || byName.value.size() != 3 || byName.value[0].name != "Alice" || byName.value[1].name != "Bob" ||
	    byName.value[2].name != "Charlie") {
		return fail(byName.errors, "rows were not ordered by name");
	}

	const auto byType = dapi.select("type");
	if (!byType || byType.value.size() != 3 || byType.value[0].type != "Home" || byType.value[1].type != "Home" ||
	    byType.value[2].type != "Work") {
		return fail(byType.errors, "rows were not ordered by type");
	}
	return 0;
}

int filterRows()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-filter", dapi); rc != 0) {
		return rc;
	}
	const CallStatus obrien = dapi.insert({-1, "O'Brien", "Home", "o@t", "m", "h", "d"});
	if (!obrien) {
		return fail(obrien.errors, "insert failed");
	}
	const CallStatus alice = dapi.insert({-1, "Alice", "Work", "a@t", "m", "h", "d"});
	if (!alice) {
		return fail(alice.errors, "insert failed");
	}

	const auto exact = dapi.select({}, Filter{"name", Compare::Equal, "O'Brien"});
	if (!exact || exact.value.size() != 1 || exact.value[0].name != "O'Brien") {
		return fail(exact.errors, "equal filter missed O'Brien");
	}

	const auto like = dapi.select({}, Filter{"name", Compare::Like, "%Brien"});
	if (!like || like.value.size() != 1 || like.value[0].name != "O'Brien") {
		return fail(like.errors, "like filter missed O'Brien");
	}

	const auto home = dapi.select({}, Filter{"type", Compare::Equal, "Home"});
	if (!home || home.value.size() != 1 || home.value[0].type != "Home") {
		return fail(home.errors, "type filter missed Home");
	}

	const auto none = dapi.select({}, Filter{"name", Compare::Equal, "missing"});
	if (!none || !none.value.empty()) {
		return fail(none.errors, "missing name should be an empty result");
	}
	return 0;
}

int updateRow()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-update", dapi); rc != 0) {
		return rc;
	}
	const CallStatus inserted = dapi.insert({-1, "Alpha", "Home", "a@t", "m", "old", "d"});
	if (!inserted) {
		return fail(inserted.errors, "insert failed");
	}

	const auto before = dapi.getAll();
	if (!before || before.value.size() != 1) {
		return fail(before.errors, "expected one row before update");
	}
	const CallStatus updated = dapi.update(before.value[0].id, {{"hint", "new'hint"}, {"type", "Work"}});
	if (!updated) {
		return fail(updated.errors, "update failed");
	}

	const auto after = dapi.select({}, Filter{"hint", Compare::Equal, "new'hint"});
	if (!after || after.value.size() != 1 || after.value[0].type != "Work" || after.value[0].name != "Alpha") {
		return fail(after.errors, "updated row did not match");
	}
	return 0;
}

int deleteRow()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-delete", dapi); rc != 0) {
		return rc;
	}
	const CallStatus alpha = dapi.insert({-1, "Alpha", "Home", "a@t", "m", "h", "d"});
	if (!alpha) {
		return fail(alpha.errors, "insert failed");
	}
	const CallStatus beta = dapi.insert({-1, "Beta", "Work", "b@t", "m", "h", "d"});
	if (!beta) {
		return fail(beta.errors, "insert failed");
	}

	const auto before = dapi.getAll();
	if (!before || before.value.size() != 2) {
		return fail(before.errors, "expected two rows before delete");
	}
	const int        alphaId = before.value[0].name == "Alpha" ? before.value[0].id : before.value[1].id;
	const CallStatus removed = dapi.deleteById(alphaId);
	if (!removed) {
		return fail(removed.errors, "delete failed");
	}

	const auto after = dapi.getAll();
	if (!after || after.value.size() != 1 || after.value[0].name != "Beta") {
		return fail(after.errors, "Beta should be the only remaining row");
	}
	return 0;
}

int checkPassword()
{
	// RFC 1321: MD5("abc") and MD5(""). Hashing does not need an open database.
	const std::string abcHash{"900150983cd24fb0d6963f7d28e17f72"};
	const std::string emptyHash{"d41d8cd98f00b204e9800998ecf8427e"};
	Dapi bare;
	if (bare.createHash("abc") != abcHash || bare.createHash("") != emptyHash) {
		return fail({}, "createHash did not match RFC 1321");
	}

	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-check", dapi); rc != 0) {
		return rc;
	}
	const CallStatus alphaRow = dapi.insert({-1, "Alpha", "Home", "a@t", abcHash, "h", "d"});
	if (!alphaRow) {
		return fail(alphaRow.errors, "insert failed");
	}
	const CallStatus betaRow = dapi.insert({-1, "Beta", "Work", "b@t", emptyHash, "h", "d"});
	if (!betaRow) {
		return fail(betaRow.errors, "insert failed");
	}

	const auto rows = dapi.getAll();
	if (!rows) {
		return fail(rows.errors, "inserted rows were not found");
	}
	const auto alpha = std::ranges::find_if(rows.value, [](const Reminder& reminder) { return reminder.name == "Alpha"; });
	const auto beta  = std::ranges::find_if(rows.value, [](const Reminder& reminder) { return reminder.name == "Beta"; });
	if (alpha == rows.value.end() || beta == rows.value.end()) {
		return fail({}, "inserted rows were not found");
	}

	// The failed call keeps its own errors. A later call must not clear them.
	const auto negative = dapi.checkPassword(-1, "abc");
	if (negative.ok() || negative.errors.size() != 1) {
		return fail(negative.errors, "negative id should fail");
	}
	if (dapi.createHash("abc") != abcHash) {
		return fail({}, "createHash did not match RFC 1321");
	}
	const auto afterHash = dapi.getAll();
	if (!afterHash || afterHash.value.size() != 2 || negative.errors.size() != 1) {
		return fail(afterHash.errors, "a later call replaced the earlier error");
	}
	const auto matched = dapi.checkPassword(alpha->id, "abc");
	if (!matched || !matched.value) {
		return fail(matched.errors, "abc should match Alpha");
	}
	const auto wrongCase = dapi.checkPassword(alpha->id, "ABC");
	if (!wrongCase || wrongCase.value) {
		return fail(wrongCase.errors, "password check is case sensitive");
	}
	const auto emptyOnAlpha = dapi.checkPassword(alpha->id, "");
	if (!emptyOnAlpha || emptyOnAlpha.value) {
		return fail(emptyOnAlpha.errors, "empty password should not match Alpha");
	}
	const auto emptyOnBeta = dapi.checkPassword(beta->id, "");
	if (!emptyOnBeta || !emptyOnBeta.value) {
		return fail(emptyOnBeta.errors, "empty password should match Beta");
	}
	const auto abcOnBeta = dapi.checkPassword(beta->id, "abc");
	if (!abcOnBeta || abcOnBeta.value) {
		return fail(abcOnBeta.errors, "abc should not match Beta");
	}

	const CallStatus upper = dapi.update(alpha->id, {{"md5", "900150983CD24FB0D6963F7D28E17F72"}});
	if (!upper) {
		return fail(upper.errors, "update failed");
	}
	const auto upperMatch = dapi.checkPassword(alpha->id, "abc");
	if (!upperMatch || !upperMatch.value) {
		return fail(upperMatch.errors, "uppercase stored hash should match");
	}

	const CallStatus replaced = dapi.update(alpha->id, {{"md5", dapi.createHash("other secret")}});
	if (!replaced) {
		return fail(replaced.errors, "replaced hash should match only the new password");
	}
	const auto newMatch = dapi.checkPassword(alpha->id, "other secret");
	if (!newMatch || !newMatch.value) {
		return fail(newMatch.errors, "replaced hash should match only the new password");
	}
	const auto oldMatch = dapi.checkPassword(alpha->id, "abc");
	if (!oldMatch || oldMatch.value) {
		return fail(oldMatch.errors, "replaced hash should match only the new password");
	}

	const auto missing = dapi.checkPassword(9999, "abc");
	if (missing.ok()) {
		return fail(missing.errors, "missing row should be an error");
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
		return fail({}, std::format("{} inserts failed", failures.load()));
	}
	const auto rows = dapi.getAll();
	if (!rows || rows.value.size() != perThread * 2) {
		return fail(rows.errors, std::format("expected {} rows, got {}", perThread * 2, rows.value.size()));
	}
	return 0;
}

// One thread fails a select while another lists. Each result keeps its own errors.
int concurrentErrors()
{
	Dapi dapi;
	if (const int rc = openFresh("/tmp/testdb-calls", dapi); rc != 0) {
		return rc;
	}
	const CallStatus inserted = dapi.insert({-1, "Alpha", "Home", "a@t", "", "h", "d"});
	if (!inserted) {
		return fail(inserted.errors, "insert failed");
	}

	constexpr int    rounds = 50;
	std::atomic<int> badSelect{0};
	std::atomic<int> badList{0};

	std::thread selector([&] {
		for (int i = 0; i < rounds; ++i) {
			const auto listed = dapi.select("not-a-column");
			if (listed.ok() || listed.errors.size() != 1 || listed.value.size() != 0 ||
			    listed.errors[0].find("Unknown column") == std::string::npos) {
				badSelect.fetch_add(1);
			}
		}
	});
	std::thread lister([&] {
		for (int i = 0; i < rounds; ++i) {
			const auto listed = dapi.getAll();
			if (!listed.ok() || listed.value.size() != 1) {
				badList.fetch_add(1);
			}
		}
	});
	selector.join();
	lister.join();

	if (badSelect != 0 || badList != 0) {
		return fail({}, std::format("select mismatches {}, list mismatches {}", badSelect.load(), badList.load()));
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
                                                            {"concurrent_errors", concurrentErrors},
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
