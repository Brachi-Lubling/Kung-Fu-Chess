add_executable(kfc_server src/main.cpp)
target_link_libraries(kfc_server PRIVATE kfc_core kfc_rules)
