#include "paramManager.h"
#include "simulation.h"
#include "simulationOutput.h"
#include "support/temporaryDirectory.h"

#include <cstddef>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

namespace BS {
namespace {

class ConfigFixture {
    Test::TemporaryDirectory directory{"biosim4-application-"};

public:
    void writeConfig(std::string_view contents) const
    {
        std::ofstream file(config);
        file << contents;
        file.close();
        REQUIRE(file.good());
    }

    std::string config = (directory.path() / "test.ini").string();
};

TEST_CASE("ParamManager initializes the simulation defaults", "[Application][ParamManager]")
{
    ParamManager manager;
    const Params &params = manager.getParamRef();
    manager.setDefaults();

    CHECK(params.sizeX == 128);
    CHECK(params.sizeY == 128);
    CHECK(params.population == 3000);
    CHECK(params.stepsPerGeneration == 300);
    CHECK(params.genomeComparisonMethod == GenomeComparisonMethod::HammingBits);
    CHECK(params.genomeAnalysisStride == params.videoStride);
    CHECK(params.updateGraphLogStride == params.videoStride);
    CHECK_FALSE(params.deterministic);
    CHECK(params.parameterChangeGenerationNumber == 0);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager reads configuration values and preserves unspecified defaults",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        # Comments and blank lines are allowed.
        SiZeX = 24
        population = 32  # agents
        pointMutationRate = 0.125
        deterministic = true
        saveVideo = 0
        logDir = ./test-logs/
        videoStride = 7
        genomeAnalysisStride = videoStride
        updateGraphLogStride = videoStride
        genomeComparisonMethod = 2
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);
    const Params &params = manager.getParamRef();

    CHECK(params.sizeX == 24);
    CHECK(params.sizeY == 128);
    CHECK(params.population == 32);
    CHECK(params.pointMutationRate == 0.125);
    CHECK(params.deterministic);
    CHECK_FALSE(params.saveVideo);
    CHECK(params.logDir == "./test-logs/");
    CHECK(params.videoStride == 7);
    CHECK(params.genomeAnalysisStride == 7);
    CHECK(params.updateGraphLogStride == 7);
    CHECK(params.genomeComparisonMethod == GenomeComparisonMethod::HammingBytes);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager keeps valid settings when later values are invalid",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        sizeX = 24
        sizeX = 1
        numThreads = 2
        numThreads = 0
        pointMutationRate = 0.125
        pointMutationRate = 1.25
        saveVideo = false
        saveVideo = maybe
        unknownSetting = 9
        RNGSeed = 456
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);
    const Params &params = manager.getParamRef();

    CHECK(params.sizeX == 24);
    CHECK(params.numThreads == 2);
    CHECK(params.pointMutationRate == 0.125);
    CHECK_FALSE(params.saveVideo);
    CHECK(params.RNGSeed == 456);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager keeps its settings when the config file is missing",
                 "[Application][ParamManager]")
{
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    CHECK_NOTHROW(manager.updateFromConfigFile(0));
    CHECK(manager.getParamRef().population == 3000);
    CHECK(manager.getParamRef().parameterChangeGenerationNumber == 0);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager activates overrides at their configured generation",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        responsiveness = 0.5
        responsiveness@2 = 0.25
        responsiveness@4 = 0.75
        responsiveness@invalid = 1
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    const Params &params = manager.getParamRef();

    manager.updateFromConfigFile(1);
    CHECK(params.responsiveness == 0.5f);
    CHECK(params.parameterChangeGenerationNumber == 0);

    manager.updateFromConfigFile(2);
    CHECK(params.responsiveness == 0.25f);
    CHECK(params.parameterChangeGenerationNumber == 2);

    manager.updateFromConfigFile(3);
    CHECK(params.responsiveness == 0.25f);
    CHECK(params.parameterChangeGenerationNumber == 2);

    manager.updateFromConfigFile(4);
    CHECK(params.responsiveness == 0.75f);
    CHECK(params.parameterChangeGenerationNumber == 4);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager reads edits to the registered config file",
                 "[Application][ParamManager]")
{
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    const Params &params = manager.getParamRef();

    writeConfig("responsiveness = 0.25\nvideoStride = 4\n");
    manager.updateFromConfigFile(0);
    CHECK(params.responsiveness == 0.25f);
    CHECK(params.videoStride == 4);

    writeConfig("responsiveness = 0.75\n");
    manager.updateFromConfigFile(1);
    CHECK(params.responsiveness == 0.75f);
    CHECK(params.videoStride == 4);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager ignores empty settings and lines without an assignment",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        population = 31
        population =
        sizeX = # missing value
        not a setting
        saveVideo = false
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    REQUIRE_NOTHROW(manager.updateFromConfigFile(0));
    CHECK(manager.getParamRef().population == 31);
    CHECK(manager.getParamRef().sizeX == 128);
    CHECK_FALSE(manager.getParamRef().saveVideo);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager accepts the largest RNG seed and rejects overflowing values",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        RNGSeed = 4294967295
        RNGSeed = 4294967296
        population = 99999999999999999999999999999
        numThreads = 1
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    REQUIRE_NOTHROW(manager.updateFromConfigFile(0));
    CHECK(manager.getParamRef().RNGSeed == RANDOM_UINT_MAX);
    CHECK(manager.getParamRef().population == 3000);
    CHECK(manager.getParamRef().numThreads == 1);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager rejects empty or overflowing generation qualifiers",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        responsiveness = 0.25
        responsiveness@ = 0.5
        responsiveness@4294967297 = 1
        responsiveness@99999999999999999999999999999 = 1
        responsiveness@2 = 0.75
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    REQUIRE_NOTHROW(manager.updateFromConfigFile(1));
    CHECK(manager.getParamRef().responsiveness == 0.25f);
    CHECK(manager.getParamRef().parameterChangeGenerationNumber == 0);
    REQUIRE_NOTHROW(manager.updateFromConfigFile(2));
    CHECK(manager.getParamRef().responsiveness == 0.75f);
    CHECK(manager.getParamRef().parameterChangeGenerationNumber == 2);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager supports decimal and scientific rate values without accepting junk",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        pointMutationRate = 2.5e-1
        pointMutationRate = 0.5suffix
        deletionRatio = 0.625
        geneInsertionDeletionRate = 0
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);

    CHECK(manager.getParamRef().pointMutationRate == 0.25);
    CHECK(manager.getParamRef().deletionRatio == 0.625);
    CHECK(manager.getParamRef().geneInsertionDeletionRate == 0.0);
}

class RecordingOutput final : public SimulationOutput {
public:
    using StepAndGeneration = std::pair<unsigned, unsigned>;
    using PopulationAndSampleCount = std::pair<unsigned, unsigned>;
    using GraphUpdate = std::pair<std::size_t, std::string>;

    struct Epoch {
        unsigned generation;
        unsigned survivors;
        unsigned deaths;
        unsigned firstIndividualAge;
    };

    void printSensorsActions() override { ++sensorActionReports; }

    void startWorld(const Grid &grid, const People &, const Params &params) override
    {
        ++worldStarts;
        worldWidth = grid.sizeX();
        worldHeight = grid.sizeY();
        initialPopulation = params.population;
        graphCommand = params.graphLogUpdateCommand;
    }

    void reportInvalidSensorReading(Sensor, float) override {}

    void saveVideoFrame(unsigned step, unsigned generation) override
    {
        frames.emplace_back(step, generation);
    }

    void saveGenerationVideo(unsigned generation) override { videos.push_back(generation); }

    void updateGraphLog(const std::string &command) override
    {
        graphUpdates.emplace_back(epochs.size(), command);
    }

    void appendEpochLog(unsigned generation, unsigned survivors, unsigned deaths,
                        const People &people, const Params &, RandomUintGenerator &) override
    {
        epochs.push_back({generation, survivors, deaths, people[1].age});
    }

    void displaySampleGenomes(const People &, unsigned population, unsigned count) override
    {
        samples.emplace_back(population, count);
    }

    unsigned sensorActionReports = 0;
    unsigned worldStarts = 0;
    unsigned worldWidth = 0;
    unsigned worldHeight = 0;
    unsigned initialPopulation = 0;
    std::vector<StepAndGeneration> frames;
    std::vector<unsigned> videos;
    std::string graphCommand;
    std::vector<GraphUpdate> graphUpdates;
    std::vector<Epoch> epochs;
    std::vector<PopulationAndSampleCount> samples;
};

TEST_CASE_METHOD(ConfigFixture, "Simulation reports its world and generations through SimulationOutput",
                 "[Application][Simulation]")
{
    const std::string settings = R"ini(
        sizeX = 16
        sizeY = 12
        population = 24
        stepsPerGeneration = 2
        maxGenerations = 4
        numThreads = 1
        deterministic = true
        RNGSeed = 12345
        # Migration distance admits every living individual with working neural wiring.
        challenge = 7
        pointMutationRate = 0
        sexualReproduction = false
        chooseParentsByFitness = false
        videoStride = 2
        videoSaveFirstFrames = 0
        updateGraphLogStride = 3
        genomeAnalysisStride = 2
        displaySampleGenomes = 1
    )ini";

    bool optionalOutputEnabled = false;
    SECTION("Video and graph output follow their configured schedules")
    {
        optionalOutputEnabled = true;
    }
    SECTION("Disabled video and graph output generate no callbacks")
    {
        optionalOutputEnabled = false;
    }
    writeConfig(settings + (optionalOutputEnabled
        ? "\nsaveVideo = true\nupdateGraphLog = true\n"
        : "\nsaveVideo = false\nupdateGraphLog = false\n"));

    RecordingOutput output;
    Simulation simulation(output);
    std::string program = "biosim4";
    std::string filename = config;
    char *argv[] = {program.data(), filename.data(), nullptr};
    simulation.run(2, argv);

    CHECK(output.sensorActionReports == 1);
    CHECK(output.worldStarts == 1);
    CHECK(output.worldWidth == 16);
    CHECK(output.worldHeight == 12);
    CHECK(output.initialPopulation == 24);

    REQUIRE(output.epochs.size() == 4);
    for (unsigned generation = 0; generation < output.epochs.size(); ++generation) {
        CAPTURE(generation);
        const auto &epoch = output.epochs[generation];
        CHECK(epoch.generation == generation);
        CHECK(epoch.survivors > 0);
        CHECK(epoch.survivors <= output.initialPopulation);
        CHECK(epoch.deaths == 0);
        CHECK(epoch.firstIndividualAge == 2);
    }

    const std::vector<RecordingOutput::PopulationAndSampleCount> expectedSamples{{24, 1}, {24, 1}, {24, 3}};
    CHECK(output.samples == expectedSamples);

    if (optionalOutputEnabled) {
        const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{{0, 0}, {1, 0}, {0, 2}, {1, 2}};
        CHECK(output.frames == expectedFrames);
        CHECK(output.videos == std::vector<unsigned>{0, 2});
        CHECK_FALSE(output.graphCommand.empty());
        const std::vector<RecordingOutput::GraphUpdate> expectedGraphUpdates{
            {0, output.graphCommand}, {1, output.graphCommand}, {3, output.graphCommand},
        };
        CHECK(output.graphUpdates == expectedGraphUpdates);
    } else {
        CHECK(output.frames.empty());
        CHECK(output.videos.empty());
        CHECK(output.graphUpdates.empty());
    }
}

} // namespace
} // namespace BS
