add_library(dapi SHARED
    src/dapi.cpp
    src/Dapi_Impl.cpp)
target_include_directories(dapi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(dapi PUBLIC model SQLite3::SQLite3)
