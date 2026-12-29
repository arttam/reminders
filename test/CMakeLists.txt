add_executable(DBTests src/dbtests.cpp)
target_link_libraries(DBTests PRIVATE dapi model_json)

# Smokes
add_test(NAME Smoke.success COMMAND DBTests smoke_success)
add_test(NAME Smoke.failure COMMAND DBTests smoke_failure)
set_property(TEST Smoke.failure PROPERTY WILL_FAIL TRUE)

# Around DB. insert_reminders reuses the file left by create_reminders.
add_test(NAME DB.init_db COMMAND DBTests init_db)
add_test(NAME DB.create.table COMMAND DBTests create_reminders)
add_test(NAME DB.populate.table COMMAND DBTests insert_reminders)

# Each of these builds its own file, so it can run on its own.
add_test(NAME DB.empty COMMAND DBTests empty_table)
add_test(NAME DB.order COMMAND DBTests order_rows)
add_test(NAME DB.filter COMMAND DBTests filter_rows)
add_test(NAME DB.update COMMAND DBTests update_row)
add_test(NAME DB.delete COMMAND DBTests delete_row)
add_test(NAME DB.check COMMAND DBTests check_password)
add_test(NAME DB.threads COMMAND DBTests concurrent_inserts)
add_test(NAME DB.errors COMMAND DBTests concurrent_errors)
add_test(NAME DB.json COMMAND DBTests reminder_json)
