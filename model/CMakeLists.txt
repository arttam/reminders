# The reminder record. No JSON, so the database library can use it on its own.
add_library(model INTERFACE)
target_include_directories(model INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Serialisation of that record. A client that wants JSON and not SQLite links this.
add_library(model_json INTERFACE)
target_link_libraries(model_json INTERFACE model nlohmann_json::nlohmann_json)
