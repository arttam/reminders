#include <sqlite3.h>

#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <filesystem>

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
std::vector<int> fieldMaxLen;

const std::string getAll("select rowid, * from reminders order by {{ORDER}}");
const std::string getSome("select rowid, * from reminders where {{WHERE}}");
const std::string getMexLength("select max(length(rowid)), max(length(name)), max(length(type)), max(length(login)), max(length(md5)), max(length(hint)), max(length(details)) from reminders");



int main(int argc, char **argv)
{
   std::filesystem::path binPath(argv[0]);
   binPath.replace_filename("reminders.db");

	sqlite3 *db;
	if (int rc = sqlite3_open(binPath.c_str(), &db); rc) {
		std::cerr << "Error opening DB " << sqlite3_errmsg(db) << std::endl;
		return -1;
	}
	std::cout << "Opened DB succeessfully" << std::endl;


	char      *possibleError{nullptr};
	const auto reportError([&possibleError, &db](const std::string &callType) {
		std::cerr << "Failed to " << callType << " : "
		          << (possibleError == nullptr ? "" : possibleError) << std::endl;
		sqlite3_free(possibleError);
		sqlite3_close(db);
	});

   const auto populateMaxFieldLenght(
         [](void *pToVector, int columnCount, char **columnValues, char **columnNames)
         {
            std::vector<int>* pVector = reinterpret_cast<std::vector<int>* >(pToVector);
            for (int colNr = 0; colNr < columnCount; ++colNr) {
               pVector->emplace_back(std::stoi(columnValues[colNr]));
            }
            return 0;
         });

   if (int rc = sqlite3_exec(db, getMexLength.c_str(), populateMaxFieldLenght, &fieldMaxLen, &possibleError);
       rc != SQLITE_OK) {
      reportError("OBTAINING MAX LENGTH");
      return -1;
   }

   std::string orderBy{"rowid"};
	std::vector<Reminder> reminders;

	const auto populateReminders(
	    [](void *pToReminders, int columnsCount, char **columnValues, char **columnNames) {
		    Reminder reminder;
		    for (int colNr = 0; colNr < columnsCount; ++colNr) {
			    switch (static_cast<ReminderField>(colNr)) {
				    case ReminderField::ID:
					    reminder.id = std::stoi(columnValues[colNr]);
					    break;
				    case ReminderField::NAME:
					    reminder.name = columnValues[colNr];
					    break;
				    case ReminderField::TYPE:
					    reminder.type = columnValues[colNr];
					    break;
				    case ReminderField::LOGIN:
					    reminder.login = columnValues[colNr];
					    break;
				    case ReminderField::MD5:
					    reminder.md5 = columnValues[colNr];
					    break;
				    case ReminderField::HINT:
					    reminder.hint = columnValues[colNr];
					    break;
				    case ReminderField::DETAILS:
					    reminder.details = columnValues[colNr];
					    break;
			    }
		    }

		    std::vector<Reminder> *pMap = reinterpret_cast<std::vector<Reminder> *>(pToReminders);
		    pMap->emplace_back(reminder);

		    return 0;
	    });

	const auto showReminders([&reminders]() {
		if (!reminders.empty()) {
			for (const auto &r : reminders) {
				std::cout 
               << std::right << std::setw(fieldMaxLen[0] + 1) << r.id << "| " 
               << std::left << std::setw(fieldMaxLen[1] + 1) << r.name << "| " 
               << std::setw(fieldMaxLen[2] + 1) << r.type << "| " 
               << std::setw(fieldMaxLen[3] + 1) << r.login << "| "
               << std::setw(fieldMaxLen[4] + 1) << r.md5 << "| " 
               << std::setw(fieldMaxLen[5] + 1) << r.hint << "| " 
               << std::setw(fieldMaxLen[6] + 1) << r.details
               << std::endl;
			}
		}
		else {
			std::cout << "Nothing to show, reminders are empty" << std::endl;
		}
	});

	const auto buildQuery([](const std::string &order) {
		std::string query(getAll);
		auto        orderPos = query.find("{{ORDER}}");
		query.replace(orderPos, 9, order);

      return query;
	});

	const auto buildSearch([](const std::string &where) {
		std::string query(getSome);
		auto        filterPos = query.find("{{WHERE}}");
		query.replace(filterPos, 9, where);

      return query;
	});

   std::string queryStr;
	std::string command;

   const auto listReminders([]() {
   });

   const auto searchReminders([]() {
   });

   const auto editReminder([]() {
   });

   const auto addReminder([]() {
   });

   const auto delReminder([]() {
   });

   std::cout << "\n: ";
	std::getline(std::cin, command);
	while (!command.empty() && command[0] != 'q') {
		switch (command[0]) {
			case 'l':
			case 'L': {
               if (command.size() == 1) {
                    queryStr = buildQuery("rowid");
               }
               else {
                  switch(command[1]) {
                     case 'n':
                     case 'N':
                        queryStr = buildQuery("name");
                        break;
                     case 't':
                     case 'T':
                        queryStr = buildQuery("type");
                        break;
                     case 'l':
                     case 'L':
                        queryStr = buildQuery("login");
                        break;
                  }
               }
            }
            break;
         case 's':
         case 'S':
            if (command.size() == 1) {
               // Plain search
               command.erase(0, 2);
               queryStr = buildSearch(command);
            }
            else {
               switch(command[1]) {
                  case 'n':
                  case 'N': {
                               command.replace(0, 3, "name like '");
                               command.append("'");
                            }
                     break;
                  case 'l':
                  case 'L':{
                               command.replace(0, 3, "login like '");
                               command.append("'");
                            }

                     break;
                  case 't':
                  case 'T':{
                               command.replace(0, 3, "type like '");
                               command.append("'");
                            }

                     break;
               }
               queryStr = buildSearch(command);
               std::cout << "Searching like: " << queryStr << std::endl;
            }
            break;
      }

      if (int rc = sqlite3_exec(db, queryStr.c_str(), populateReminders, &reminders, &possibleError);
          rc != SQLITE_OK) {
         reportError("QUERY RECORDS");
         return -1;
      }

      showReminders();
      reminders.clear();

      std::cout << "\n: ";
      std::getline(std::cin, command);
   }
   

	sqlite3_close(db);

	return 0;
}
