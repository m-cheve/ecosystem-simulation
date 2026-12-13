#include "ecosim/SimulationController.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

using ecosim::FixedTimestep;
using ecosim::SimulationConfig;
using ecosim::SimulationController;
using ecosim::Vec2;
using ecosim::World;

namespace {

constexpr Vec2 kWorldSize{100.0f, 80.0f};
constexpr int kPerSecond = SimulationController::kStepsPerSecond;

/// A small configuration: fast tests, agents that live for a while.
SimulationConfig smallConfig() {
    SimulationConfig config;
    config.initialAgentCount = 20;
    config.initialFoodCount = 40;
    return config;
}

/// One agent that dies during the very first step: its energy is smaller
/// than the metabolism of one step (1 / 60), and there is no food.
SimulationConfig doomedConfig() {
    SimulationConfig config;
    config.initialAgentCount = 1;
    config.initialFoodCount = 0;
    config.foodSpawnPerSecond = 0.0f;
    config.initialEnergy = 0.001f;
    return config;
}

/// Exact equality of every agent and every piece of food.
bool sameWorld(const World& a, const World& b) {
    if (a.tickCount() != b.tickCount() || a.agents().size() != b.agents().size() ||
        a.food().size() != b.food().size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.agents().size(); ++i) {
        const ecosim::Agent& x = a.agents()[i];
        const ecosim::Agent& y = b.agents()[i];
        if (!(x.position == y.position) || !(x.velocity == y.velocity) || x.energy != y.energy ||
            x.genome.maxSpeed != y.genome.maxSpeed ||
            x.genome.perceptionRadius != y.genome.perceptionRadius) {
            return false;
        }
    }
    for (std::size_t i = 0; i < a.food().size(); ++i) {
        if (!(a.food()[i].position == b.food()[i].position) || a.food()[i].energy != b.food()[i].energy) {
            return false;
        }
    }
    return true;
}

bool sameStats(const ecosim::PopulationStats& a, const ecosim::PopulationStats& b) {
    return a.agentCount == b.agentCount && a.foodCount == b.foodCount &&
           a.meanEnergy == b.meanEnergy && a.meanSpeed == b.meanSpeed &&
           a.meanPerception == b.meanPerception;
}

} // namespace

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TEST_CASE("A new controller has a populated world and one sample at t = 0", "[controller]") {
    const SimulationController controller(kWorldSize, smallConfig(), 42);

    REQUIRE(controller.world().width() == kWorldSize.x);
    REQUIRE(controller.world().height() == kWorldSize.y);
    REQUIRE(controller.world().agents().size() == 20);
    REQUIRE(controller.world().food().size() == 40);
    REQUIRE(controller.world().tickCount() == 0);
    REQUIRE(controller.seed() == 42);
    REQUIRE_FALSE(controller.paused());
    REQUIRE(controller.speed() == 1.0);

    REQUIRE(controller.history().capacity() == SimulationController::kDefaultHistoryCapacity);
    REQUIRE(controller.history().size() == 1);
    REQUIRE(controller.history().latest().time == 0.0);
    REQUIRE(sameStats(controller.history().latest().stats, controller.world().stats()));
}

TEST_CASE("The world is the one a plain World would create", "[controller]") {
    const SimulationController controller(kWorldSize, smallConfig(), 7);
    World expected(kWorldSize.x, kWorldSize.y, smallConfig(), 7);
    expected.populate();
    REQUIRE(sameWorld(controller.world(), expected));
}

TEST_CASE("Invalid parameters are rejected at construction", "[controller][error]") {
    SimulationConfig invalid;
    invalid.eatRadius = -1.0f;
    REQUIRE_THROWS_AS(SimulationController(kWorldSize, invalid, 0), std::invalid_argument);
    REQUIRE_THROWS_AS(SimulationController({0.0f, 10.0f}, smallConfig(), 0), std::invalid_argument);
    REQUIRE_THROWS_AS(SimulationController(kWorldSize, smallConfig(), 0, 0), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// Speed and pause
// ---------------------------------------------------------------------------

TEST_CASE("setSpeed() accepts the documented range only", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);

    controller.setSpeed(SimulationController::kMinSpeed);
    REQUIRE(controller.speed() == SimulationController::kMinSpeed);
    controller.setSpeed(SimulationController::kMaxSpeed);
    REQUIRE(controller.speed() == SimulationController::kMaxSpeed);
    controller.setSpeed(2.5);

    for (const double bad : {0.0, -1.0, SimulationController::kMinSpeed / 2.0,
                             SimulationController::kMaxSpeed * 2.0,
                             std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity()}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(controller.setSpeed(bad), std::invalid_argument);
        REQUIRE(controller.speed() == 2.5);
    }
}

TEST_CASE("A paused controller does not advance, and does not accumulate time", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    controller.setPaused(true);
    REQUIRE(controller.paused());

    REQUIRE(controller.update(10.0) == 0);
    REQUIRE(controller.world().tickCount() == 0);

    // Resuming: the 10 paused seconds are not replayed. Half a step is not enough for one step.
    controller.setPaused(false);
    REQUIRE(controller.update(SimulationController::kStepSeconds / 2.0) == 0);
    REQUIRE(controller.world().tickCount() == 0);
}

// ---------------------------------------------------------------------------
// update()
// ---------------------------------------------------------------------------

TEST_CASE("update() runs as many steps as a FixedTimestep would", "[controller]") {
    // The same sequence of frames, given to a controller and to a FixedTimestep
    // with the same parameters: the step counts must match frame by frame.
    for (const double speed : {1.0, 0.125, 3.0, 16.0}) {
        CAPTURE(speed);
        SimulationController controller(kWorldSize, smallConfig(), 3);
        controller.setSpeed(speed);
        FixedTimestep reference(SimulationController::kStepSeconds, SimulationController::kMaxStepsPerFrame);

        std::uint64_t total = 0;
        for (const double frame : {1.0 / 60.0, 1.0 / 60.0, 0.007, 0.0, 0.033, 1.0 / 144.0, 0.25, 0.016}) {
            const int expected = reference.advance(frame * speed);
            REQUIRE(controller.update(frame) == expected);
            total += static_cast<std::uint64_t>(expected);
            REQUIRE(controller.world().tickCount() == total);
        }
    }
}

TEST_CASE("A very long frame runs at most kMaxStepsPerFrame steps", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    REQUIRE(controller.update(100.0) == SimulationController::kMaxStepsPerFrame);
    REQUIRE(controller.world().tickCount() == SimulationController::kMaxStepsPerFrame);
}

TEST_CASE("update() rejects an invalid frame time and leaves everything unchanged", "[controller][error]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    for (const double bad : {-0.01, std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity()}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(controller.update(bad), std::invalid_argument);
        controller.setPaused(true); // also rejected when paused
        REQUIRE_THROWS_AS(controller.update(bad), std::invalid_argument);
        controller.setPaused(false);
    }
    REQUIRE(controller.world().tickCount() == 0);
    REQUIRE(controller.history().size() == 1);
}

TEST_CASE("The controller gives exactly the world of a plain World stepped by hand", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 99);
    controller.setSpeed(4.0);
    for (int frame = 0; frame < 120; ++frame) controller.update(1.0 / 60.0);
    for (int i = 0; i < 5; ++i) controller.stepOnce();

    World expected(kWorldSize.x, kWorldSize.y, smallConfig(), 99);
    expected.populate();
    for (std::uint64_t i = 0; i < controller.world().tickCount(); ++i) {
        expected.step(SimulationController::kStepSeconds);
    }
    REQUIRE(controller.world().tickCount() > 400);
    REQUIRE(sameWorld(controller.world(), expected));
}

// ---------------------------------------------------------------------------
// stepOnce() and sampling
// ---------------------------------------------------------------------------

TEST_CASE("stepOnce() runs one step, even when paused", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    controller.stepOnce();
    REQUIRE(controller.world().tickCount() == 1);

    controller.setPaused(true);
    controller.stepOnce();
    controller.stepOnce();
    REQUIRE(controller.world().tickCount() == 3);
    REQUIRE(controller.paused());
}

TEST_CASE("stepOnce() does not use the accumulated time", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    // Accumulate 0.7 of a step, then step by hand: the 0.7 is still waiting.
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.7) == 0);
    controller.stepOnce();
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.4) == 1);
    REQUIRE(controller.world().tickCount() == 2);
}

TEST_CASE("One sample is recorded per simulated second", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 5);

    for (int i = 0; i < kPerSecond - 1; ++i) controller.stepOnce();
    REQUIRE(controller.history().size() == 1); // only t = 0 so far

    controller.stepOnce(); // tick 60
    REQUIRE(controller.history().size() == 2);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
    REQUIRE(sameStats(controller.history().latest().stats, controller.world().stats()));

    for (int i = 0; i < 2 * kPerSecond; ++i) controller.stepOnce();
    REQUIRE(controller.history().size() == 4);
    for (std::size_t i = 1; i < controller.history().size(); ++i) {
        REQUIRE(controller.history().at(i).time > controller.history().at(i - 1).time);
    }
}

TEST_CASE("The history keeps only the most recent samples", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 5, 3);
    for (int i = 0; i < 5 * kPerSecond; ++i) controller.stepOnce();
    REQUIRE(controller.history().size() == 3);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
}

// ---------------------------------------------------------------------------
// Extinction
// ---------------------------------------------------------------------------

TEST_CASE("Extinction pauses the controller and stops the frame", "[controller]") {
    SimulationController controller(kWorldSize, doomedConfig(), 0);
    REQUIRE(controller.world().agents().size() == 1);

    // One second is due (60 steps), but the agent dies in the first one.
    REQUIRE(controller.update(1.0) == 1);
    REQUIRE(controller.paused());
    REQUIRE(controller.world().agents().empty());
    REQUIRE(controller.world().tickCount() == 1);

    // The extinction is recorded, although tick 1 is not a whole second.
    REQUIRE(controller.history().size() == 2);
    REQUIRE(controller.history().latest().stats.agentCount == 0);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
}

TEST_CASE("Extinction by stepOnce() also pauses", "[controller]") {
    SimulationController controller(kWorldSize, doomedConfig(), 0);
    controller.stepOnce();
    REQUIRE(controller.paused());
    REQUIRE(controller.history().size() == 2);
}

TEST_CASE("Extinction on a whole second is recorded only once", "[controller]") {
    // The agent survives 59 steps and dies in the 60th, which is also a sampling step.
    SimulationConfig config = doomedConfig();
    config.metabolismPerSecond = 1.0f;
    config.moveCostPerUnit = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.initialEnergy = 0.99f; // 59 steps cost 0.9833, 60 steps cost 1
    SimulationController controller(kWorldSize, config, 0);

    for (int i = 0; i < kPerSecond - 1; ++i) controller.stepOnce();
    REQUIRE_FALSE(controller.world().agents().empty());
    REQUIRE_FALSE(controller.paused());

    controller.stepOnce();
    REQUIRE(controller.world().agents().empty());
    REQUIRE(controller.paused());
    REQUIRE(controller.history().size() == 2); // t = 0 and t = 1, not a third one
}

TEST_CASE("A world that starts without agents is not paused by the extinction rule", "[controller]") {
    SimulationConfig config = smallConfig();
    config.initialAgentCount = 0;
    SimulationController controller(kWorldSize, config, 0);
    REQUIRE(controller.update(0.5) > 0);
    REQUIRE_FALSE(controller.paused());
}

// ---------------------------------------------------------------------------
// reset()
// ---------------------------------------------------------------------------

TEST_CASE("reset() starts a new world and a new history", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    controller.setSpeed(2.0);
    controller.setPaused(true);
    for (int i = 0; i < 3 * kPerSecond; ++i) controller.stepOnce();

    SimulationConfig other = smallConfig();
    other.initialAgentCount = 5;
    controller.reset(other, 77);

    REQUIRE(controller.seed() == 77);
    REQUIRE(controller.world().tickCount() == 0);
    REQUIRE(controller.world().agents().size() == 5);
    REQUIRE(controller.world().config().initialAgentCount == 5);
    REQUIRE(controller.history().size() == 1);
    REQUIRE(controller.history().latest().time == 0.0);
    // Pause and speed are kept.
    REQUIRE(controller.paused());
    REQUIRE(controller.speed() == 2.0);

    World expected(kWorldSize.x, kWorldSize.y, other, 77);
    expected.populate();
    REQUIRE(sameWorld(controller.world(), expected));
}

TEST_CASE("reset() empties the accumulated time", "[controller]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.9) == 0);
    controller.reset(smallConfig(), 1);
    // Without the reset of the accumulator, 0.9 + 0.2 would give one step.
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.2) == 0);
}

TEST_CASE("reset() with an invalid configuration changes nothing", "[controller][error]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    for (int i = 0; i < 90; ++i) controller.stepOnce();
    const std::uint64_t ticks = controller.world().tickCount();
    const std::size_t samples = controller.history().size();

    SimulationConfig invalid = smallConfig();
    invalid.offspringEnergyFraction = 2.0f;
    REQUIRE_THROWS_AS(controller.reset(invalid, 555), std::invalid_argument);

    REQUIRE(controller.seed() == 1);
    REQUIRE(controller.world().tickCount() == ticks);
    REQUIRE(controller.history().size() == samples);
    REQUIRE(controller.world().config().initialAgentCount == 20);
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("A huge but finite frame is accepted at any speed", "[controller][edge]") {
    // frameSeconds is valid (finite, >= 0), but frameSeconds * speed() overflows
    // to infinity: this must not be reported as an invalid frame.
    for (const double speed : {1.0, SimulationController::kMaxSpeed}) {
        CAPTURE(speed);
        SimulationController controller(kWorldSize, smallConfig(), 0);
        controller.setSpeed(speed);
        REQUIRE(controller.update(std::numeric_limits<double>::max()) ==
                SimulationController::kMaxStepsPerFrame);
        REQUIRE(controller.world().tickCount() == SimulationController::kMaxStepsPerFrame);
        // The excess is discarded: the next empty frame runs nothing.
        REQUIRE(controller.update(0.0) == 0);
    }
}

TEST_CASE("Extinction in the middle of a frame stops exactly at the fatal step", "[controller][edge]") {
    // Only the metabolism costs energy: 1 per second, so 1/60 per step.
    SimulationConfig config = doomedConfig();
    config.metabolismPerSecond = 1.0f;
    config.moveCostPerUnit = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.initialEnergy = 0.49f; // 29 steps cost 0.4833, 30 steps cost 0.5
    SimulationController controller(kWorldSize, config, 0);

    REQUIRE(controller.update(1.0) == 30);
    REQUIRE(controller.paused());
    REQUIRE(controller.world().tickCount() == 30);
    REQUIRE(controller.history().size() == 2);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
    REQUIRE(sameStats(controller.history().latest().stats, controller.world().stats()));

    // Paused: further frames do nothing.
    REQUIRE(controller.update(1.0) == 0);
    REQUIRE(controller.world().tickCount() == 30);
}

TEST_CASE("After an extinction, resuming does not replay the rest of the frame", "[controller][edge]") {
    SimulationController controller(kWorldSize, doomedConfig(), 0);
    REQUIRE(controller.update(0.5) == 1); // 30 steps were due, only 1 ran
    controller.setPaused(false);
    REQUIRE(controller.update(0.0) == 0);
    REQUIRE(controller.world().tickCount() == 1);
}

TEST_CASE("A resumed extinct world runs normally and keeps sampling every second", "[controller][edge]") {
    SimulationController controller(kWorldSize, doomedConfig(), 0);
    controller.stepOnce(); // extinction at tick 1
    REQUIRE(controller.paused());
    REQUIRE(controller.history().size() == 2);

    controller.setPaused(false);
    for (int i = 1; i < 2 * kPerSecond; ++i) controller.stepOnce(); // up to tick 120
    REQUIRE_FALSE(controller.paused()); // no new extinction: there was nothing to kill
    REQUIRE(controller.world().tickCount() == 2 * kPerSecond);
    REQUIRE(controller.history().size() == 4); // t = 0, extinction, t = 1, t = 2
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
}

TEST_CASE("A world without agents records one sample per second and is never paused", "[controller][edge]") {
    SimulationConfig config = smallConfig();
    config.initialAgentCount = 0;
    SimulationController controller(kWorldSize, config, 0);
    for (int i = 0; i < 3 * kPerSecond; ++i) controller.stepOnce();
    REQUIRE_FALSE(controller.paused());
    REQUIRE(controller.history().size() == 4);
}

TEST_CASE("Samples use the time of the world, even far from the start", "[controller][edge]") {
    // elapsedTime() accumulates 1/60 at each step, so it drifts away from
    // tickCount() / 60: samples must follow the world, not the tick count.
    SimulationController controller(kWorldSize, smallConfig(), 2, 1);
    for (int i = 0; i < 20 * kPerSecond; ++i) {
        controller.stepOnce();
        if (controller.world().tickCount() % kPerSecond == 0) {
            REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
        }
    }
}

TEST_CASE("A history of capacity 1 always holds the newest sample", "[controller][edge]") {
    SimulationController controller(kWorldSize, smallConfig(), 4, 1);
    REQUIRE(controller.history().size() == 1);
    for (int i = 0; i < kPerSecond; ++i) controller.stepOnce();
    REQUIRE(controller.history().size() == 1);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
}

TEST_CASE("reset() keeps the pause set by an extinction and the history capacity", "[controller][edge]") {
    SimulationController controller(kWorldSize, doomedConfig(), 0, 7);
    controller.stepOnce();
    REQUIRE(controller.paused());

    controller.reset(smallConfig(), 3);
    REQUIRE(controller.paused());
    REQUIRE(controller.history().capacity() == 7);
    REQUIRE(controller.history().size() == 1);
    REQUIRE(sameStats(controller.history().latest().stats, controller.world().stats()));
    REQUIRE(controller.update(1.0) == 0);
}

TEST_CASE("After reset(), samples follow the time of the new world", "[controller][edge]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    for (int i = 0; i < kPerSecond + 17; ++i) controller.stepOnce(); // off a whole second
    controller.reset(smallConfig(), 2);

    for (int i = 0; i < kPerSecond - 1; ++i) controller.stepOnce();
    REQUIRE(controller.history().size() == 1); // a full second is needed again
    controller.stepOnce();
    REQUIRE(controller.history().size() == 2);
    REQUIRE(controller.history().latest().time == controller.world().elapsedTime());
    REQUIRE(controller.history().at(0).time == 0.0);
}

TEST_CASE("reset() can start a world that dies at once, and extinction still pauses", "[controller][edge]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    controller.reset(doomedConfig(), 0);
    REQUIRE_FALSE(controller.paused());
    REQUIRE(controller.update(1.0) == 1);
    REQUIRE(controller.paused());
    REQUIRE(controller.history().size() == 2);
}

TEST_CASE("reset() with an invalid configuration keeps the world, the samples and the accumulated time",
          "[controller][edge][error]") {
    SimulationController controller(kWorldSize, smallConfig(), 1);
    for (int i = 0; i < 90; ++i) controller.stepOnce();
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.9) == 0);
    const ecosim::StatsSample latest = controller.history().latest();

    SimulationConfig invalid = smallConfig();
    invalid.initialEnergy = 0.0f;
    REQUIRE_THROWS_AS(controller.reset(invalid, 555), std::invalid_argument);

    World expected(kWorldSize.x, kWorldSize.y, smallConfig(), 1);
    expected.populate();
    for (int i = 0; i < 90; ++i) expected.step(SimulationController::kStepSeconds);
    REQUIRE(sameWorld(controller.world(), expected));
    REQUIRE(controller.history().latest().time == latest.time);
    REQUIRE(sameStats(controller.history().latest().stats, latest.stats));
    // The 0.9 step accumulated before the failed reset is still there.
    REQUIRE(controller.update(SimulationController::kStepSeconds * 0.2) == 1);
}

TEST_CASE("update(0) never steps and never throws", "[controller][edge]") {
    SimulationController controller(kWorldSize, smallConfig(), 0);
    for (int i = 0; i < 10; ++i) REQUIRE(controller.update(0.0) == 0);
    REQUIRE(controller.world().tickCount() == 0);
    REQUIRE(controller.history().size() == 1);
}
