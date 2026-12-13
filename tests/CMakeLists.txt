include(FetchContent)
FetchContent_Declare(Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG v3.7.1)
FetchContent_MakeAvailable(Catch2)

add_executable(ecosim_tests
  test_world.cpp
  test_fixed_timestep.cpp
  test_vec2.cpp
  test_simulation_config.cpp
  test_world_agents.cpp
  test_world_edge_cases.cpp
  test_behaviour.cpp
  test_genome.cpp
  test_stats.cpp
  test_reproduction.cpp
  test_spatial_grid.cpp
  test_food_grid.cpp
  test_config_io.cpp
  test_camera.cpp
  test_stats_history.cpp
  test_simulation_controller.cpp
)
target_link_libraries(ecosim_tests PRIVATE ecosim::ui Catch2::Catch2WithMain)
# Same warnings as the library: a warning in a test is as real as one in src/.
ecosim_set_warnings(ecosim_tests)
include(Catch)
catch_discover_tests(ecosim_tests)