add_executable(ecosim_bench bench_step.cpp)
target_link_libraries(ecosim_bench PRIVATE ecosim::core)
ecosim_set_warnings(ecosim_bench)
