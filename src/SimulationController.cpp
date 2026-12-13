#include "ecosim/SimulationController.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace ecosim {

SimulationController::SimulationController(Vec2 worldSize, const SimulationConfig& config,
                                           std::uint64_t seed, std::size_t historyCapacity)
    : worldSize_(worldSize),
      seed_(seed),
      world_(worldSize.x, worldSize.y, config, seed),
      timestep_(kStepSeconds, kMaxStepsPerFrame),
      history_(historyCapacity)
{
    world_.populate();
    history_.push({world_.elapsedTime(), world_.stats()});
}

const World& SimulationController::world() const noexcept { return world_; }
const StatsHistory& SimulationController::history() const noexcept { return history_; }
std::uint64_t SimulationController::seed() const noexcept { return seed_; }
bool SimulationController::paused() const noexcept { return paused_; }
void SimulationController::setPaused(bool paused) noexcept { paused_ = paused; }
double SimulationController::speed() const noexcept { return speed_; }

void SimulationController::setSpeed(double speed) {
    if (!(std::isfinite(speed) && speed >= kMinSpeed && speed <= kMaxSpeed)) {
        throw std::invalid_argument("speed is out of range");
    }
    speed_ = speed;
}

int SimulationController::update(double frameSeconds) {
    if (!(std::isfinite(frameSeconds) && frameSeconds >= 0)) {
        throw std::invalid_argument("frameSeconds must be finite and >= 0");
    }
    if (paused()) return 0;

    // frameSeconds is finite, but frameSeconds * speed() can still overflow to
    // infinity, which FixedTimestep rejects: clamp it, the timestep then caps
    // the frame at kMaxStepsPerFrame like any other very long frame.
    const double simulatedSeconds =
        std::min(frameSeconds * speed(), std::numeric_limits<double>::max());
    const int steps = timestep_.advance(simulatedSeconds);
    for (int i = 0; i < steps; ++i) {
        if (paused()) return i;
        runOneStep();
    }

    return steps;
}

void SimulationController::stepOnce() { runOneStep(); }

void SimulationController::reset(const SimulationConfig& config, std::uint64_t seed) {
    World newWorld(worldSize_.x, worldSize_.y, config, seed);
    newWorld.populate();

    const StatsSample sample = {newWorld.elapsedTime(), newWorld.stats()};
    FixedTimestep newTimestep(timestep_.stepSeconds(), timestep_.maxStepsPerFrame());

    world_ = std::move(newWorld);
    timestep_ = newTimestep;
    seed_ = seed;

    history_.clear();
    history_.push(sample);
}

void SimulationController::runOneStep() {
    // Sampling rule of the class comment.
    const bool hadAgents = !world_.agents().empty();
    world_.step(kStepSeconds);

    const bool wholeSecond = world_.tickCount() % kStepsPerSecond == 0;
    const bool extinction = hadAgents && world_.agents().empty();
    if (wholeSecond || extinction) {
        history_.push({world_.elapsedTime(), world_.stats()});
    }
    if (extinction) paused_ = true;
}

} // namespace ecosim
