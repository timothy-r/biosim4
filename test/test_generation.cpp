#include "../src/application/include/simulation.h"
#include "simulationPresentation.h"
#include "support/temporaryDirectory.h"
#include "../src/common/include/gridBuilder.h"
#include "../src/domain/include/individualBuilder.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {

struct SimulationGenerationTestAccess {
    static constexpr unsigned rightHalfChallenge = Simulation::CHALLENGE_RIGHT_HALF;
    static constexpr unsigned circleChallenge = Simulation::CHALLENGE_CIRCLE;
    static constexpr unsigned neighborCountChallenge = Simulation::CHALLENGE_STRING;
    static constexpr unsigned weightedCenterChallenge = Simulation::CHALLENGE_CENTER_WEIGHTED;
    static constexpr unsigned againstWallChallenge = Simulation::CHALLENGE_AGAINST_ANY_WALL;
    static constexpr unsigned touchWallChallenge = Simulation::CHALLENGE_TOUCH_ANY_WALL;
    static constexpr unsigned migrateChallenge = Simulation::CHALLENGE_MIGRATE_DISTANCE;
    static constexpr unsigned nearBarrierChallenge = Simulation::CHALLENGE_NEAR_BARRIER;
    static constexpr unsigned pairsChallenge = Simulation::CHALLENGE_PAIRS;

    static std::pair<bool, float> survival(const Simulation &simulation, const Individual &individual,
                                           unsigned challenge)
    {
        return simulation.passedSurvivalCriterion(individual, challenge);
    }

    static void endStep(Simulation &simulation)
    {
        simulation.endOfStep(0, 0, generator(simulation));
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
    void resetWorld(unsigned challenge = SimulationGenerationTestAccess::rightHalfChallenge)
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
                 << "chooseParentsByFitness = false\n"
                 << "logDir = " << directory.path().string() << '\n';
        settings.close();
        REQUIRE(settings.good());

        SimulationGenerationTestAccess::resetWorld(simulation, config.string().c_str());
        REQUIRE(params.population == population);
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

    for (uint16_t index = 1; index <= params.population; ++index) {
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

        for (uint16_t index = 1; index <= params.population; ++index) {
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

        for (uint16_t index = 1; index <= params.population; ++index) {
            REQUIRE(people[index].genome);
            CHECK(people[index].genome->size() == params.genomeInitialLengthMin);
        }
    }

    CHECK(signals.getMagnitude(0, survivorLoc) == 0);
    CHECK(signals.getMagnitude(1, survivorLoc) == 0);
    CHECK(grid.isBarrierAt(Coord{6, 2}));
    for (uint16_t index = 1; index <= params.population; ++index) {
        const Individual &individual = people[index];
        CHECK(individual.alive);
        CHECK(individual.age == 0);
        CHECK(individual.index == index);
        REQUIRE(grid.isInBounds(individual.loc));
        CHECK(grid.at(individual.loc) == index);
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

TEST_CASE_METHOD(GenerationFixture, "Circle survival includes its radius and grades distance from the center",
                 "[Generation][Survival]")
{
    resetWorld();
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {4, 2};
    auto [inside, weight] = SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::circleChallenge);
    CHECK(inside);
    CHECK(weight == Catch::Approx(2.0 / 3.0));

    individual.loc = {6, 2};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::circleChallenge) == std::make_pair(true, 0.0f));

    individual.loc = {7, 2};
    CHECK_FALSE(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::circleChallenge).first);
}

TEST_CASE_METHOD(GenerationFixture, "Neighbor-count survival accepts one or more nearby agents",
                 "[Generation][Survival][NeighborCount]")
{
    resetWorld(SimulationGenerationTestAccess::neighborCountChallenge);
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {5, 3};
    REQUIRE(grid.set(individual.loc, 1));
    bool survives = false;

    SECTION("An isolated agent fails")
    {
    }
    SECTION("One orthogonal neighbor is enough")
    {
        REQUIRE(grid.set({6, 3}, 2));
        survives = true;
    }
    SECTION("One diagonal neighbor is enough")
    {
        REQUIRE(grid.set({6, 4}, 2));
        survives = true;
    }
    SECTION("Two neighbors also qualify")
    {
        REQUIRE(grid.set({6, 3}, 2));
        REQUIRE(grid.set({6, 4}, 3));
        survives = true;
    }
    SECTION("A barrier and an agent outside the radius do not count")
    {
        REQUIRE(grid.setBarrier({6, 3}));
        REQUIRE(grid.set({7, 3}, 2));
    }

    const auto result = SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::neighborCountChallenge);
    CHECK(result.first == survives);
    CHECK(result.second == (survives ? 1.0f : 0.0f));
}

TEST_CASE_METHOD(GenerationFixture, "Neighbor-count survival excludes an agent on the border",
                 "[Generation][Survival][NeighborCount]")
{
    resetWorld(SimulationGenerationTestAccess::neighborCountChallenge);
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {0, 3};
    REQUIRE(grid.set(individual.loc, 1));
    REQUIRE(grid.set({1, 3}, 2));

    const auto result = SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::neighborCountChallenge);
    CHECK_FALSE(result.first);
    CHECK(result.second == 0.0f);
}

TEST_CASE_METHOD(GenerationFixture, "Weighted center survival accepts the center and excludes dead individuals",
                 "[Generation][Survival]")
{
    resetWorld();
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {6, 4};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::weightedCenterChallenge) == std::make_pair(true, 1.0f));

    individual.loc = {8, 4};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::weightedCenterChallenge) == std::make_pair(true, 0.5f));

    individual.alive = false;
    CHECK_FALSE(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::weightedCenterChallenge).first);
}

TEST_CASE_METHOD(GenerationFixture, "Against-wall survival recognizes every edge of the rectangular arena",
                 "[Generation][Survival]")
{
    resetWorld();
    auto &individual = people[1];
    individual.alive = true;
    const std::array<Coord, 4> edges{{{0, 3}, {11, 3}, {5, 0}, {5, 7}}};

    for (Coord edge : edges) {
        individual.loc = edge;
        CHECK(SimulationGenerationTestAccess::survival(
            simulation, individual, SimulationGenerationTestAccess::againstWallChallenge).first);
    }
    individual.loc = {5, 3};
    CHECK_FALSE(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::againstWallChallenge).first);
}

TEST_CASE_METHOD(GenerationFixture, "Survival criteria use the initialized grid dimensions",
                 "[Generation][Survival][GridDimensions]")
{
    resetWorld();
    REQUIRE(params.sizeX == 12);
    REQUIRE(params.sizeY == 8);
    grid.init(8, 6);

    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {5, 2};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::rightHalfChallenge).first);

    individual.loc = {4, 3};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::weightedCenterChallenge) == std::make_pair(true, 1.0f));

    individual.loc = {7, 2};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::againstWallChallenge).first);
    individual.loc = {3, 5};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::againstWallChallenge).first);
}

TEST_CASE_METHOD(GenerationFixture, "Touch-wall survival remembers a wall hit after the agent leaves it",
                 "[Generation][Survival]")
{
    resetWorld(SimulationGenerationTestAccess::touchWallChallenge);
    for (uint16_t index = 1; index <= params.population; ++index) {
        people[index].loc = {5, 3};
        people[index].challengeBits = 0;
    }
    auto &individual = people[1];
    individual.alive = true;
    CHECK_FALSE(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::touchWallChallenge).first);

    individual.loc = {5, 7};
    SimulationGenerationTestAccess::endStep(simulation);
    individual.loc = {5, 6};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::touchWallChallenge).first);
    CHECK(people[2].challengeBits == 0);
}

TEST_CASE_METHOD(GenerationFixture, "Barrier survival uses the nearest center on the grid",
                 "[Generation][Survival]")
{
    resetWorld();
    grid.zeroFill();
    REQUIRE(grid.addBarrierCenter({0, 0}));
    REQUIRE(grid.addBarrierCenter({8, 2}));
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {5, 2};

    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::nearBarrierChallenge) == std::make_pair(true, 0.5f));

    individual.loc = {0, 7};
    CHECK_FALSE(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::nearBarrierChallenge).first);
}

TEST_CASE_METHOD(GenerationFixture, "Pairs survival requires a partner without other neighbors",
                 "[Generation][Survival][GridQueries]")
{
    resetWorld();
    auto &individual = people[1];
    individual.alive = true;
    individual.loc = {4, 3};
    REQUIRE(grid.set(individual.loc, 1));

    bool qualifies = false;
    SECTION("A lone agent has no partner") {}
    SECTION("An isolated diagonal pair qualifies")
    {
        REQUIRE(grid.set({5, 4}, 2));
        qualifies = true;
    }
    SECTION("A partner with another neighbor disqualifies the pair")
    {
        REQUIRE(grid.set({5, 3}, 2));
        REQUIRE(grid.set({6, 3}, 3));
    }
    SECTION("An agent with two neighbors does not qualify")
    {
        REQUIRE(grid.set({4, 4}, 2));
        REQUIRE(grid.set({5, 3}, 3));
    }

    const auto result = SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::pairsChallenge);
    CHECK(result.first == qualifies);
    CHECK(result.second == (qualifies ? 1.0f : 0.0f));
}

TEST_CASE_METHOD(GenerationFixture, "Migration survival scales distance from birth by the longer world dimension",
                 "[Generation][Survival]")
{
    resetWorld();
    auto genome = std::make_shared<Genome>();
    genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
    auto &individual = people[1];
    individual.initialize(1, {4, 2}, genome, Dir{Compass::N}, 4, 4);
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::migrateChallenge) == std::make_pair(true, 0.0f));

    individual.loc = {4, 5};
    CHECK(SimulationGenerationTestAccess::survival(
        simulation, individual, SimulationGenerationTestAccess::migrateChallenge) == std::make_pair(true, 0.25f));
}

} // namespace BS
