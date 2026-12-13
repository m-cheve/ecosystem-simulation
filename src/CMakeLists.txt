include(FetchContent)
# A release archive with a checksum: faster than cloning the whole repository,
# and the build fails if the downloaded file was altered.
# SYSTEM: the warnings of our strict flags are not reported inside its headers.
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM)
FetchContent_MakeAvailable(nlohmann_json)

add_library(ecosim_core
  Vec2.cpp
  ConfigIO.cpp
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
# PRIVATE: ConfigIO.hpp does not include the JSON library, so the users of
# ecosim_core (app, tests, bench) do not need it.
target_link_libraries(ecosim_core PRIVATE nlohmann_json::nlohmann_json)
ecosim_set_warnings(ecosim_core)

# The logic of the interactive viewer (camera, history of statistics, control
# of the simulation), without any graphics library: tested like the core.
add_library(ecosim_ui
  Camera.cpp
  StatsHistory.cpp
  SimulationController.cpp
)
add_library(ecosim::ui ALIAS ecosim_ui)
target_link_libraries(ecosim_ui PUBLIC ecosim::core)
ecosim_set_warnings(ecosim_ui)
