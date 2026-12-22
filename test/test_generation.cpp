#include "../src/application/include/simulation.h"
#include "simulationPresentation.h"
#include "support/temporaryDirectory.h"
#include "../src/common/include/gridBuilder.h"
#include "../src/domain/include/challenge.h"
#include "../src/domain/include/individualBuilder.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {

struct SimulationGenerationTestAccess {
    static void stepIndividual(Simulation &simulation, Individual &individual, unsigned generation)
    {
        const auto settings = simulation.stepSettings(generation);
        simulation.stepIndividual(individual, 0, settings, generator(simulation));
    }

    static bool reload(Simulation &simulation, unsigned generation)
    {
        return simulation.reloadSettings(generation);
    }

    static void endStep(Simulation &simulation)
    {
        simulation.endOfStep(0, 0, simulation.stepSettings(0), generator(simulation));
    }

    static void resetWorld(Simulation &simulation, const char *config)
    {
        simulation.paramManager.setDefaults();
        simulation.paramManager.registerConfigFile(config);
        simulation.paramManager.updateFromConfigFile(0);
        simulation.initializeWorld();
    }

    static Grid &grid(Simulation &simulation) { return simulation.grid; }
    static Signals &signals(Simulation &simulation) { return simulation.signals; }
    static People &people(Simulation &simulation) { return simulation.people; }
    static const Params &params(const Simulation &simulation) { return simulation.params; }
    static RandomUintGenerator &generator(Simulation &simulation) { return simulation.generators.front(); }

    static void initializeNewGeneration(Simulation &simulation, const std::vector<std::shared_ptr<Genome>> &parents)
    {
        simulation.buildPopulation(generator(simulation), parents);
    }

    static unsigned spawnNewGeneration(Simulation &simulation, unsigned generation, unsigned murderCount)
    {
        return simulation.spawnNewGeneration(generation, murderCount, generator(simulation));
    }
};

namespace {

constexpr uint16_t population = 3;

class GenerationFixture {
    Test::TemporaryDirectory directory{"biosim4-generation-"};

public:
    void resetWorld(unsigned challenge = Challenge::RightHalf, bool chooseParentsByFitness = false)
    {
        const auto config = directory.path() / "generation.ini";
        std::ofstream settings(config);
        settings << "sizeX = 12\n"
                 << "sizeY = 8\n"
                 << "population = " << population << '\n'
                 << "signalLayers = 2\n"
                 << "saveVideo = false\n"
                 << "numThreads = 1\n"
                 << "deterministic = true\n"
                 << "RNGSeed = 12345\n"
                 << "challenge = " << challenge << '\n'
                 << "barrierType = " << GridBuilder::vertical_bar << '\n'
                 << "genomeInitialLengthMin = 4\n"
                 << "genomeInitialLengthMax = 4\n"
                 << "genomeMaxLength = 8\n"
                 << "maxNumberNeurons = 4\n"
                 << "longProbeDistance = 7\n"
                 << "pointMutationRate = 0\n"
                 << "sexualReproduction = false\n"
                 << "chooseParentsByFitness = " << (chooseParentsByFitness ? "true" : "false") << '\n'
                 << "logDir = " << directory.path().string() << '\n';
        settings.close();
        REQUIRE(settings.good());

        SimulationGenerationTestAccess::resetWorld(simulation, config.string().c_str());
        REQUIRE(params.startup.population == population);
        REQUIRE(params.logDir == directory.path().string());
    }

    std::filesystem::path epochLog() const
    {
        return directory.path() / "epoch-log.txt";
    }

    SimulationPresentation presentation;
    Simulation simulation{presentation};
    Grid &grid = SimulationGenerationTestAccess::grid(simulation);
    People &people = SimulationGenerationTestAccess::people(simulation);
    Signals &signals = SimulationGenerationTestAccess::signals(simulation);
    const Params &params = SimulationGenerationTestAccess::params(simulation);
};

} // namespace

TEST_CASE_METHOD(GenerationFixture, "New generation rebuilds occupancy and clears all signal layers", "[Generation]")
{
    resetWorld();

    const Coord oldLocation{0, 0};
    const Coord oldBarrier{0, 1};
    const Coord newBarrier{6, 2};
    REQUIRE(grid.set(oldLocation, 1));
    REQUIRE(grid.setBarrier(oldBarrier));
    people[1].index = 1;
    people[1].loc = oldLocation;
    people[1].alive = true;
    people[1].age = 17;
    signals.increment(0, oldLocation);
    signals.increment(1, oldLocation);

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    SimulationGenerationTestAccess::initializeNewGeneration(simulation, {parent});
    CHECK_FALSE(std::filesystem::exists(epochLog()));

    CHECK_FALSE(grid.isBarrierAt(oldBarrier));
    CHECK(grid.isBarrierAt(newBarrier));
    std::array<unsigned, population + 1> appearances{};
    for (int16_t x = 0; x < grid.sizeX(); ++x) {
        for (int16_t y = 0; y < grid.sizeY(); ++y) {
            const Coord loc{x, y};
            CHECK(signals.getMagnitude(0, loc) == 0);
            CHECK(signals.getMagnitude(1, loc) == 0);
            if (grid.isOccupiedAt(loc)) {
                const auto index = grid.at(loc);
                REQUIRE(index < appearances.size());
                ++appearances[index];
                CHECK(people[index].loc == loc);
            }
        }
    }

    for (uint16_t index = 1; index <= params.startup.population; ++index) {
        const Individual &individual = people[index];
        CHECK(appearances[index] == 1);
        CHECK(individual.index == index);
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        REQUIRE(individual.genome);
        CHECK(individual.genome->genes() == parent->genes());
    }
}

TEST_CASE_METHOD(GenerationFixture, "Simulation breeds eligible survivors or restarts after extinction", "[Generation]")
{
    resetWorld();

    auto parentGenome = std::make_shared<Genome>();
    parentGenome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    auto outsideGenome = std::make_shared<Genome>();
    outsideGenome->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_X, 8192});
    auto unwiredGenome = std::make_shared<Genome>();
    unwiredGenome->add(Gene{SENSOR, LOC_X, NEURON, 0, 8192});

    const Coord survivorLoc{9, 2};
    const Coord outsideLoc{1, 2};
    const Coord unwiredLoc{10, 2};
    people[1].initialize(1, survivorLoc, parentGenome, Dir{Compass::N}, 7, 4);
    people[2].initialize(2, outsideLoc, outsideGenome, Dir{Compass::N}, 7, 4);
    people[3].initialize(3, unwiredLoc, unwiredGenome, Dir{Compass::N}, 7, 4);
    REQUIRE(grid.set(survivorLoc, 1));
    REQUIRE(grid.set(outsideLoc, 2));
    REQUIRE(grid.set(unwiredLoc, 3));
    REQUIRE(people[3].nnet.connections.empty());
    signals.increment(0, survivorLoc);
    signals.increment(1, survivorLoc);

    const auto spawnAndCheckReport = [this](unsigned expectedSurvivors) {
        constexpr unsigned generation = 7;
        constexpr unsigned murderCount = 2;

        CHECK(SimulationGenerationTestAccess::spawnNewGeneration(simulation, generation, murderCount) == expectedSurvivors);
        std::ifstream report(epochLog());
        unsigned reportedGeneration;
        unsigned reportedSurvivors;
        float diversity;
        double genomeLength;
        unsigned reportedMurders;
        REQUIRE(static_cast<bool>(report >> reportedGeneration >> reportedSurvivors >> diversity
                                  >> genomeLength >> reportedMurders));
        CHECK(reportedGeneration == generation);
        CHECK(reportedSurvivors == expectedSurvivors);
        CHECK(reportedMurders == murderCount);
        std::string extra;
        CHECK_FALSE(static_cast<bool>(report >> extra));
    };

    SECTION("Only a living individual in the survival region with working wiring breeds")
    {
        spawnAndCheckReport(1);

        for (uint16_t index = 1; index <= params.startup.population; ++index) {
            const auto &genome = people[index].genome;
            REQUIRE(genome);
            CHECK(genome != parentGenome);
            CHECK(genome->genes() == parentGenome->genes());
        }
    }

    SECTION("With no eligible parents, a random population is initialized")
    {
        people[1].alive = false;
        REQUIRE(grid.set(survivorLoc, Grid::EMPTY));

        spawnAndCheckReport(0);

        for (uint16_t index = 1; index <= params.startup.population; ++index) {
            REQUIRE(people[index].genome);
            CHECK(people[index].genome->size() == params.startup.genomeInitialLengthMin);
        }
    }

    CHECK(signals.getMagnitude(0, survivorLoc) == 0);
    CHECK(signals.getMagnitude(1, survivorLoc) == 0);
    CHECK(grid.isBarrierAt(Coord{6, 2}));
    for (uint16_t index = 1; index <= params.startup.population; ++index) {
        const Individual &individual = people[index];
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        CHECK(individual.index == index);
        REQUIRE(grid.isInBounds(individual.loc));
        CHECK(grid.at(individual.loc) == index);
    }
}

TEST_CASE_METHOD(GenerationFixture, "Fitness-ranked reproduction puts the highest-scoring genome first",
                 "[Generation][ParentSelection]")
{
    resetWorld(Challenge::CenterWeighted, true);
    auto lowFitness = std::make_shared<Genome>();
    lowFitness->add(Gene{SENSOR, LOC_X, ACTION, MOVE_X, 8192});
    auto highFitness = std::make_shared<Genome>();
    highFitness->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_Y, 8192});

    people[1].initialize(1, {8, 4}, lowFitness, Dir{Compass::N}, 7, 4);
    people[2].initialize(2, {6, 4}, highFitness, Dir{Compass::N}, 7, 4);
    people[3].alive = false;
    people[3].genome = lowFitness;
    REQUIRE(grid.set(people[1].loc, 1));
    REQUIRE(grid.set(people[2].loc, 2));

    // With two eligible parents, asexual fitness selection clones the first genome.
    REQUIRE(SimulationGenerationTestAccess::spawnNewGeneration(simulation, 0, 0) == 2);
    for (uint16_t index = 1; index <= params.startup.population; ++index) {
        REQUIRE(people[index].genome);
        CHECK(people[index].genome->genes() == highFitness->genes());
    }
}

TEST_CASE_METHOD(GenerationFixture, "Altruism starts filtering eligible parents for kinship after generation ten",
                 "[Generation][ParentSelection][Altruism]")
{
    resetWorld(Challenge::Altruism);
    auto parentGenome = std::make_shared<Genome>();
    parentGenome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    auto unrelatedGenome = std::make_shared<Genome>();
    unrelatedGenome->add(Gene{SENSOR, LOC_Y, ACTION, MOVE_X, -8193});
    REQUIRE(parentGenome->similarity(unrelatedGenome, params.genomeComparisonMethod) < 0.7f);
    auto sacrificedGenome = parentGenome;
    unsigned generation = 11;
    unsigned expectedParents = 10;
    bool parentAlive = true;

    SECTION("Generation ten accepts the eligible parent without a kinship match")
    {
        generation = 10;
        sacrificedGenome = unrelatedGenome;
        expectedParents = 1;
    }
    SECTION("Generation eleven keeps one entry per kinship pass")
    {
    }
    SECTION("Generation eleven rejects an unrelated parent")
    {
        sacrificedGenome = unrelatedGenome;
        expectedParents = 0;
    }
    SECTION("A sacrifice without an eligible parent leaves the pool empty")
    {
        parentAlive = false;
        expectedParents = 0;
    }

    people[1].initialize(1, {3, 2}, parentGenome, Dir{Compass::N}, 7, 4);
    if (!parentAlive) {
        people[1].alive = false;
    } else {
        REQUIRE(grid.set(people[1].loc, 1));
    }
    people[2].initialize(2, {9, 6}, sacrificedGenome, Dir{Compass::N}, 7, 4);
    REQUIRE(grid.set(people[2].loc, 2));
    people[3].alive = false;
    people[3].genome = parentGenome;

    REQUIRE(SimulationGenerationTestAccess::spawnNewGeneration(simulation, generation, 0) == expectedParents);
    for (uint16_t index = 1; index <= params.startup.population; ++index) {
        REQUIRE(people[index].genome);
        if (expectedParents == 0) {
            CHECK(people[index].genome->size() == params.startup.genomeInitialLengthMin);
        } else {
            CHECK(people[index].genome->genes() == parentGenome->genes());
        }
    }
}

TEST_CASE("A rejected epoch record leaves the random stream unchanged for the next population",
          "[Generation][EpochLog]")
{
    class RejectingOutput final : public SimulationOutput {
    public:
        void printSensorsActions() override {}
        void startWorld(const Grid &, const People &) override {}
        void reportInvalidSensorReading(Sensor, float) override {}
        void saveVideoFrame(unsigned, unsigned, unsigned, unsigned) override {}
        void saveGenerationVideo(unsigned, const std::string &) override {}
        void updateGraphLog(const std::string &) override {}
        void displaySampleGenomes(const People &, unsigned, unsigned) override {}
        bool appendEpochLog(const EpochLogEntry &entry, const std::string &) override
        {
            records.push_back(entry);
            return false;
        }

        std::vector<EpochLogEntry> records;
    };

    Test::TemporaryDirectory directory{"biosim4-epoch-rejection-"};
    const auto config = (directory.path() / "simulation.ini").string();
    {
        std::ofstream settings(config);
        settings << R"ini(
            sizeX = 12
            sizeY = 8
            population = 2
            numThreads = 1
            deterministic = true
            RNGSeed = 12345
            challenge = 1
            barrierType = 1
            sexualReproduction = false
            pointMutationRate = 0
        )ini";
        settings.close();
        REQUIRE(settings.good());
    }

    using Access = SimulationGenerationTestAccess;
    RejectingOutput rejectingOutput;
    Simulation simulation(rejectingOutput);
    Access::resetWorld(simulation, config.c_str());
    auto &people = Access::people(simulation);
    auto &grid = Access::grid(simulation);

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    const Coord survivorLoc{9, 2};
    people[1].initialize(1, survivorLoc, parent, Dir{Compass::N}, 7, 4);
    REQUIRE(grid.set(survivorLoc, 1));
    REQUIRE_FALSE(people[1].nnet.connections.empty());
    people[2].alive = false;
    people[2].genome = parent;

    // Build the reference offspring from the same starting seed without epoch sampling.
    SimulationPresentation referenceOutput;
    Simulation reference(referenceOutput);
    Access::resetWorld(reference, config.c_str());
    Access::initializeNewGeneration(reference, {parent});

    REQUIRE(Access::spawnNewGeneration(simulation, 0, 0) == 1);
    REQUIRE(rejectingOutput.records.size() == 1);
    CHECK(rejectingOutput.records.front().averageGenomeLength == 1.0f);
    for (uint16_t index = 1; index <= people.populationSize(); ++index) {
        CAPTURE(index);
        const auto &expected = Access::people(reference)[index];
        CHECK(people[index].loc == expected.loc);
        REQUIRE(people[index].genome);
        REQUIRE(expected.genome);
        CHECK(people[index].genome->genes() == expected.genome->genes());
    }
    CHECK(Access::generator(simulation)() == Access::generator(reference)());
}

TEST_CASE("Simulation instances keep their worlds and random streams separate", "[Generation]")
{
    GenerationFixture first;
    first.resetWorld();
    GenerationFixture second;
    second.resetWorld();

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    const Coord secondLocation{1, 1};
    second.people[1].initialize(1, secondLocation, parent, Dir{Compass::N}, 7, 4);
    second.people[1].age = 17;
    REQUIRE(second.grid.set(secondLocation, 1));
    second.signals.increment(0, secondLocation);

    auto &secondGenerator = SimulationGenerationTestAccess::generator(second.simulation);
    auto expectedGenerator = secondGenerator;
    SimulationGenerationTestAccess::initializeNewGeneration(first.simulation, {parent});

    CHECK(first.grid.isBarrierAt(Coord{6, 2}));
    CHECK(first.signals.getMagnitude(0, secondLocation) == 0);
    CHECK(first.people[1].alive);
    CHECK(first.people[1].genome != parent);
    CHECK(first.params.logDir != second.params.logDir);

    CHECK_FALSE(second.grid.isBarrierAt(Coord{6, 2}));
    CHECK(second.grid.at(secondLocation) == 1);
    CHECK(second.signals.getMagnitude(0, secondLocation) == 3);
    CHECK(second.people[1].loc == secondLocation);
    CHECK(second.people[1].age == 17);
    CHECK(second.people[1].genome == parent);
    CHECK(secondGenerator() == expectedGenerator());
}

TEST_CASE_METHOD(GenerationFixture, "Spawn headings use the builder's seeded generator", "[IndividualBuilder]")
{
    resetWorld();
    Grid firstGrid;
    firstGrid.init(5, 3);
    Grid secondGrid;
    secondGrid.init(5, 3);

    RandomUintGenerator firstGenerator;
    firstGenerator.initialize(true, 12345);
    RandomUintGenerator secondGenerator;
    secondGenerator.initialize(true, 12345);
    GenomeBuilder firstGenomeBuilder{firstGenerator, 4, 4, 8, 0.0, 0.0, 0.5, false, false};
    GenomeBuilder secondGenomeBuilder{secondGenerator, 4, 4, 8, 0.0, 0.0, 0.5, false, false};
    IndividualBuilder firstBuilder{firstGenerator, firstGrid, firstGenomeBuilder, 7, 8};
    IndividualBuilder secondBuilder{secondGenerator, secondGrid, secondGenomeBuilder, 7, 8};

    auto &simulationGenerator = SimulationGenerationTestAccess::generator(simulation);
    auto expectedGenerator = simulationGenerator;

    Individual first;
    Individual second;
    firstBuilder.initIndividual(first, 1);
    secondBuilder.initIndividual(second, 1);

    CHECK(first.lastMoveDir != Compass::CENTER);
    CHECK(second.lastMoveDir == first.lastMoveDir);
    CHECK(simulationGenerator() == expectedGenerator());

    auto parent = std::make_shared<Genome>();
    parent->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    REQUIRE(firstGrid.set(first.loc, Grid::EMPTY));
    REQUIRE(secondGrid.set(second.loc, Grid::EMPTY));
    firstBuilder.reinitIndividual(first, 1, {parent});
    secondBuilder.reinitIndividual(second, 1, {parent});

    CHECK(first.lastMoveDir != Compass::CENTER);
    CHECK(second.lastMoveDir == first.lastMoveDir);
    CHECK(simulationGenerator() == expectedGenerator());
}

TEST_CASE("Reloaded population sensor radius reaches the first step of the next generation",
          "[Application][Simulation][Reload][Sensor]")
{
    Test::TemporaryDirectory directory{"biosim4-sensor-reload-"};
    const auto config = (directory.path() / "simulation.ini").string();
    {
        std::ofstream settings(config);
        settings << R"ini(
            sizeX = 12
            sizeY = 8
            population = 2
            numThreads = 1
            deterministic = true
            RNGSeed = 12345
            populationSensorRadius = 1
            populationSensorRadius@1 = 3
        )ini";
        settings.close();
        REQUIRE(settings.good());
    }

    using Access = SimulationGenerationTestAccess;
    SimulationPresentation presentation;
    Simulation simulation(presentation);
    Access::resetWorld(simulation, config.c_str());
    auto &people = Access::people(simulation);
    auto &grid = Access::grid(simulation);

    auto genome = std::make_shared<Genome>();
    genome->add(Gene{SENSOR, POPULATION_FWD, ACTION, SET_RESPONSIVENESS, 8192});
    people[1].initialize(1, {4, 4}, genome, Dir{Compass::E}, 4, 4);
    people[2].initialize(2, {6, 4}, genome, Dir{Compass::E}, 4, 4);
    REQUIRE(grid.set(people[1].loc, 1));
    REQUIRE(grid.set(people[2].loc, 2));

    Access::stepIndividual(simulation, people[1], 0);
    const float neutralResponse = (std::tanh(0.5f) + 1.0f) / 2.0f;
    CHECK(people[1].responsiveness == Catch::Approx(neutralResponse));

    REQUIRE(Access::reload(simulation, 1));
    Access::stepIndividual(simulation, people[1], 1);
    CHECK(people[1].responsiveness > neutralResponse);
}

TEST_CASE_METHOD(GenerationFixture, "Touch-wall survival remembers a wall hit after the agent leaves it",
                 "[Generation][Survival]")
{
    resetWorld(Challenge::TouchAnyWall);
    for (uint16_t index = 1; index <= params.startup.population; ++index) {
        people[index].loc = {5, 3};
        people[index].challengeBits = 0;
    }
    const auto challenge = Challenge::fromId(Challenge::TouchAnyWall);
    auto &individual = people[1];
    individual.alive = true;
    CHECK_FALSE(challenge->evaluate(individual, grid).first);

    individual.loc = {5, 7};
    SimulationGenerationTestAccess::endStep(simulation);
    individual.loc = {5, 6};
    CHECK(challenge->evaluate(individual, grid).first);
    CHECK(people[2].challengeBits == 0);
}

TEST_CASE("Reloading a challenge changes which rule records simulation steps", "[Generation][Challenge][Reload]")
{
    Test::TemporaryDirectory directory{"biosim4-challenge-reload-"};
    const auto config = (directory.path() / "test.ini").string();
    {
        std::ofstream settings(config);
        settings << R"ini(
            sizeX = 12
            sizeY = 8
            population = 1
            challenge = 7
            challenge@1 = 12
            challenge@2 = 99
            saveVideo = false
        )ini";
        settings.close();
        REQUIRE(settings.good());
    }

    using Access = SimulationGenerationTestAccess;
    SimulationPresentation presentation;
    Simulation simulation(presentation);
    Access::resetWorld(simulation, config.c_str());
    auto &individual = Access::people(simulation)[1];
    individual.loc = {5, 7};
    individual.alive = true;
    individual.challengeBits = 0;

    Access::endStep(simulation);
    CHECK(individual.challengeBits == 0);

    REQUIRE(Access::reload(simulation, 1));
    Access::endStep(simulation);
    CHECK(individual.challengeBits == 1);

    individual.challengeBits = 0;
    CHECK_FALSE(Access::reload(simulation, 2));
    Access::endStep(simulation);
    CHECK(individual.challengeBits == 1);
}

} // namespace BS
