add_library(ecosim_core
  Vec2.cpp
  Genome.cpp
  SpatialGrid.cpp
  Stats.cpp
  SimulationConfig.cpp
  World.cpp
  FixedTimestep.cpp
)
add_library(ecosim::core ALIAS ecosim_core)

target_include_directories(ecosim_core PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(ecosim_core PUBLIC cxx_std_20)
ecosim_set_warnings(ecosim_core)