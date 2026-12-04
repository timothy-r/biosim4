#include "../src/application/include/simulation.h"
#include "../src/simulationPresentation.h"
#include "../src/common/include/gridBuilder.h"
#include "../src/domain/include/individualBuilder.h"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

namespace BS {

struct SimulationGenerationTestAccess {
    static constexpr unsigned rightHalfChallenge = Simulation::CHALLENGE_RIGHT_HALF;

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
        simulation.initializeNewGeneration(parents, generator(simulation));
    }

    static unsigned spawnNewGeneration(Simulation &simulation, unsigned generation, unsigned murderCount)
    {
        return simulation.spawnNewGeneration(generation, murderCount, generator(simulation));
    }
};

namespace {

constexpr uint16_t population = 3;

class GenerationFixture {
public:
    GenerationFixture()
    {
        auto pattern = (std::filesystem::temp_directory_path() / "biosim4-generation-XXXXXX").string();
        const char *created = mkdtemp(pattern.data());
        REQUIRE(created != nullptr);
        directory = created;
    }

    ~GenerationFixture()
    {
        std::error_code error;
        std::filesystem::remove_all(directory, error);
    }

    void resetWorld()
    {
        const auto config = directory / "generation.ini";
        std::ofstream settings(config);
        settings << "sizeX = 12\n"
                 << "sizeY = 8\n"
                 << "population = " << population << '\n'
                 << "signalLayers = 2\n"
                 << "numThreads = 1\n"
                 << "deterministic = true\n"
                 << "RNGSeed = 12345\n"
                 << "challenge = " << SimulationGenerationTestAccess::rightHalfChallenge << '\n'
                 << "barrierType = " << GridBuilder::vertical_bar << '\n'
                 << "genomeInitialLengthMin = 4\n"
                 << "genomeInitialLengthMax = 4\n"
                 << "genomeMaxLength = 8\n"
                 << "maxNumberNeurons = 4\n"
                 << "longProbeDistance = 7\n"
                 << "pointMutationRate = 0\n"
                 << "sexualReproduction = false\n"
                 << "chooseParentsByFitness = false\n"
                 << "logDir = " << directory.string() << '\n';
        settings.close();
        REQUIRE(settings.good());

        SimulationGenerationTestAccess::resetWorld(simulation, config.c_str());
        REQUIRE(params.population == population);
        REQUIRE(params.logDir == directory.string());
    }

    std::filesystem::path epochLog() const
    {
        return directory / "epoch-log.txt";
    }

    SimulationPresentation presentation;
    Simulation simulation{presentation};
    Grid &grid = SimulationGenerationTestAccess::grid(simulation);
    People &people = SimulationGenerationTestAccess::people(simulation);
    Signals &signals = SimulationGenerationTestAccess::signals(simulation);
    const Params &params = SimulationGenerationTestAccess::params(simulation);

private:
    std::filesystem::path directory;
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
        unsigned genomeLength;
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
    firstGrid.init(0, 5, 3);
    Grid secondGrid;
    secondGrid.init(0, 5, 3);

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

} // namespace BS
