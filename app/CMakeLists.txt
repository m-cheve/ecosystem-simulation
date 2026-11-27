add_executable(ecosim main.cpp)
target_link_libraries(ecosim PRIVATE ecosim::core)
ecosim_set_warnings(ecosim)