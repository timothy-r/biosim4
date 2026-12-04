#include "../include/individual.h"
#include "../include/individualSensorContext.h"

#include "../../common/include/grid.h"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {

    TEST_CASE("Individuals wire the same genome using their own neuron limits", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, 0, NEURON, 0, 1});
        genome->add(Gene{SENSOR, 0, NEURON, 1, 1});
        genome->add(Gene{NEURON, 0, ACTION, 0, 1});
        genome->add(Gene{NEURON, 1, ACTION, 0, 1});

        Individual oneNeuron;
        oneNeuron.initialize(1, Coord{}, genome, Dir{}, 4, 1);

        Individual twoNeurons;
        twoNeurons.initialize(2, Coord{}, genome, Dir{}, 4, 2);

        CHECK(oneNeuron.nnet.neurons.size() == 1);
        REQUIRE(oneNeuron.nnet.connections.size() == 4);
        CHECK(oneNeuron.nnet.connections.back().sourceNum == 0);

        CHECK(twoNeurons.nnet.neurons.size() == 2);
        REQUIRE(twoNeurons.nnet.connections.size() == 4);
        CHECK(twoNeurons.nnet.connections.back().sourceNum == 1);
    }

    TEST_CASE("Individual feed-forward uses explicit sensor settings and random input", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, AGE, ACTION, MOVE_X, 8192});
        genome->add(Gene{SENSOR, RANDOM, ACTION, MOVE_Y, 8192});

        Individual individual;
        individual.initialize(1, Coord{}, genome, Dir{}, 4, 1);
        individual.age = 25;

        Grid grid;
        const IndividualSensorContext context{
            grid, 100, 2.5f, 2.0f, 4, UINT8_MAX,
            [](unsigned, Coord) -> unsigned { FAIL("Unexpected signal lookup"); return 0; },
            [](const std::shared_ptr<Genome> &, Coord) { FAIL("Unexpected genome lookup"); return 0.0f; },
            []() -> unsigned { return 0; },
            [](Sensor, float) { FAIL("Invalid sensor reading"); },
        };
        const auto actions = individual.feedForward(25, context);

        CHECK(actions[MOVE_X] == 0.25f);
        CHECK(actions[MOVE_Y] == 0.0f);
    }

    TEST_CASE("Individual sensors use the rectangular grid bounds", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_X, 8192});
        genome->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_Y, 8192});
        genome->add(Gene{SENSOR, BOUNDARY_DIST, ACTION, MOVE_FORWARD, 8192});
        genome->add(Gene{SENSOR, POPULATION, ACTION, MOVE_RL, 8192});

        Grid grid;
        grid.init(9, 5);
        grid.set(Coord{2, 3}, 1);
        Individual individual;
        individual.initialize(1, Coord{2, 3}, genome, Dir{}, 4, 1);
        const IndividualSensorContext context{
            grid, 100, 1.5f, 2.0f, 4, UINT8_MAX,
            nullptr, nullptr, nullptr,
            [](Sensor, float) { FAIL("Invalid sensor reading"); },
        };
        auto actions = individual.feedForward(0, context);

        CHECK(actions[MOVE_X] == 0.25f);
        CHECK(actions[MOVE_Y] == 0.75f);
        CHECK(actions[MOVE_FORWARD] == 1.0f / 3.0f);
        CHECK(actions[MOVE_RL] == 1.0f / 9.0f);

        individual.loc = Coord{2, 4};
        actions = individual.feedForward(0, context);

        CHECK(actions[MOVE_Y] == 1.0f);
        CHECK(actions[MOVE_FORWARD] == 0.0f);
        CHECK(actions[MOVE_RL] == 1.0f / 6.0f);
    }

    TEST_CASE("Directional sensors distinguish ahead, behind, and empty neighborhoods", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, POPULATION_FWD, ACTION, MOVE_X, 8192});
        genome->add(Gene{SENSOR, SIGNAL0_FWD, ACTION, MOVE_Y, 8192});

        Grid grid;
        grid.init(7, 5);
        const Coord center{3, 2};
        const Coord east{4, 2};
        grid.set(center, 1);

        Individual individual;
        individual.initialize(1, center, genome, Dir{Compass::E}, 4, 1);
        IndividualSensorContext context{
            grid, 100, 1.5f, 1.5f, 4, UINT8_MAX,
            [](unsigned, Coord) -> unsigned { return 0; },
            nullptr, nullptr,
            [](Sensor, float) { FAIL("Invalid sensor reading"); },
        };

        const auto empty = individual.feedForward(0, context);
        CHECK(empty[MOVE_X] == 0.5f);
        CHECK(empty[MOVE_Y] == 0.5f);

        grid.set(east, 2);
        context.signalMagnitude = [](unsigned layer, Coord loc) -> unsigned {
            CHECK(layer == 0);
            return loc == Coord{4, 2} ? UINT8_MAX : 0;
        };
        const auto ahead = individual.feedForward(0, context);
        CHECK(ahead[MOVE_X] > 0.5f);
        CHECK(ahead[MOVE_Y] > 0.5f);

        individual.lastMoveDir = Compass::W;
        const auto behind = individual.feedForward(0, context);
        CHECK(behind[MOVE_X] < 0.5f);
        CHECK(behind[MOVE_Y] < 0.5f);
    }

    TEST_CASE("Genome wiring prunes dead ends and preserves sparse driven neurons", "[Individual][NeuralWiring]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{NEURON, 3, ACTION, MOVE_X, 8192});
        genome->add(Gene{SENSOR, LOC_X, NEURON, 3, 8192});
        genome->add(Gene{SENSOR, LOC_Y, NEURON, 1, 8192});
        genome->add(Gene{NEURON, 1, NEURON, 6, 8192});

        Individual individual;
        individual.initialize(1, Coord{}, genome, Dir{}, 4, 8);
        REQUIRE(individual.nnet.connections.size() == 2);
        const Gene sensorToNeuron{SENSOR, LOC_X, NEURON, 0, 8192};
        const Gene neuronToAction{NEURON, 0, ACTION, MOVE_X, 8192};
        CHECK(individual.nnet.connections[0] == sensorToNeuron);
        CHECK(individual.nnet.connections[1] == neuronToAction);

        REQUIRE_FALSE(individual.nnet.neurons.empty());
        CHECK(individual.nnet.neurons.size() == 1);
        CHECK(individual.nnet.neurons.front().driven);

        const auto actions = individual.nnet.feedForward([](Sensor sensor) {
            CHECK(sensor == LOC_X);
            return 0.25f;
        });
        CHECK(actions[MOVE_X] == Catch::Approx(std::tanh(0.25f)));
    }

    TEST_CASE("Wiring preserves order within neuron and action connections", "[Individual][NeuralWiring]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, RANDOM, ACTION, MOVE_Y, 8192});
        genome->add(Gene{SENSOR, LOC_X, NEURON, 6, 4096});
        genome->add(Gene{NEURON, 6, ACTION, MOVE_X, 8192});
        genome->add(Gene{SENSOR, RANDOM, NEURON, 2, 4096});
        genome->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_Y, 8192});
        genome->add(Gene{NEURON, 2, ACTION, MOVE_X, 8192});

        Individual individual;
        individual.initialize(1, Coord{}, genome, Dir{}, 4, 8);
        const std::vector<Gene> expectedConnections{
            {SENSOR, LOC_X, NEURON, 1, 4096},
            {SENSOR, RANDOM, NEURON, 0, 4096},
            {SENSOR, RANDOM, ACTION, MOVE_Y, 8192},
            {NEURON, 1, ACTION, MOVE_X, 8192},
            {SENSOR, LOC_Y, ACTION, MOVE_Y, 8192},
            {NEURON, 0, ACTION, MOVE_X, 8192},
        };
        CHECK(individual.nnet.connections == expectedConnections);

        std::vector<Sensor> sensorReads;
        individual.nnet.feedForward([&](Sensor sensor) {
            sensorReads.push_back(sensor);
            return 0.25f;
        });
        CHECK(sensorReads == std::vector<Sensor>{LOC_X, RANDOM, RANDOM, LOC_Y});
    }

    TEST_CASE("Internal actions update an individual's responsiveness, oscillator, and probe", "[Individual]")
    {
        Individual individual{};
        individual.responsiveness = 0.1f;
        individual.oscPeriod = 100;
        individual.longProbeDist = 3;
        std::array<float, Action::NUM_ACTIONS> actionLevels{};

        SECTION("Neutral action levels produce the default values")
        {
            individual.applyInternalActions(actionLevels);

            CHECK(individual.responsiveness == 0.5f);
            CHECK(individual.oscPeriod == 35);
            CHECK(individual.longProbeDist == 17);
        }

        SECTION("Each state variable uses its own action level")
        {
            actionLevels[Action::SET_RESPONSIVENESS] = 1.0f;
            actionLevels[Action::SET_OSCILLATOR_PERIOD] = -1.0f;
            actionLevels[Action::SET_LONGPROBE_DIST] = 1.0f;

            individual.applyInternalActions(actionLevels);

            CHECK(individual.responsiveness == Catch::Approx(0.880797f));
            CHECK(individual.oscPeriod == 4);
            CHECK(individual.longProbeDist == 29);
        }
    }

    TEST_CASE("Migration distance is measured from birth and resets on respawn", "[Individual]")
    {
        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_X, 8192});
        Individual individual;
        individual.initialize(1, {5, 4}, genome, Dir{Compass::N}, 4, 4);
        CHECK(individual.distanceMoved() == 0.0f);

        individual.loc = {8, 8};
        CHECK(individual.distanceMoved() == 5.0f);

        individual.initialize(1, {3, 7}, genome, Dir{Compass::W}, 4, 4);
        CHECK(individual.distanceMoved() == 0.0f);
    }

} // namespace BS
