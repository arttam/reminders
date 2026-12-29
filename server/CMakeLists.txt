add_executable(reminder-server src/main.cpp)
target_link_libraries(reminder-server PRIVATE dapi model_json httplib::httplib)
