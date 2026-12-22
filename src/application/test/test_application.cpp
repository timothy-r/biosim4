#include "paramManager.h"
#include "simulation.h"
#include "simulationCommands.h"
#include "simulationOutput.h"
#include "videoSchedule.h"
#include "worldBuilder.h"
#include "support/temporaryDirectory.h"
#include "../../common/include/gridBuilder.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <fstream>
#include <future>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <omp.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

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

    void run(Simulation &simulation) const
    {
        std::string program = "biosim4";
        std::string filename = config;
        char *argv[] = {program.data(), filename.data(), nullptr};
        simulation.run(2, argv);
    }

    std::string config = (directory.path() / "test.ini").string();
};

TEST_CASE("ParamManager initializes the simulation defaults", "[Application][ParamManager]")
{
    ParamManager manager;
    const Params &params = manager.getParamRef();
    manager.setDefaults();

    CHECK(params.startup.sizeX == 128);
    CHECK(params.startup.sizeY == 128);
    CHECK(params.startup.population == 3000);
    CHECK(params.stepsPerGeneration == 300);
    CHECK(params.altruism.firstKinGeneration == 12);
    CHECK(params.altruism.similarityThreshold == 0.7f);
    CHECK(params.altruism.passesPerSacrifice == 10);
    CHECK(params.genomeComparisonMethod == GenomeComparisonMethod::HammingBits);
    CHECK(params.genomeAnalysisStride == params.videoStride);
    CHECK(params.updateGraphLogStride == params.videoStride);
    CHECK_FALSE(params.startup.deterministic);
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

    CHECK(params.startup.sizeX == 24);
    CHECK(params.startup.sizeY == 128);
    CHECK(params.startup.population == 32);
    CHECK(params.pointMutationRate == 0.125);
    CHECK(params.startup.deterministic);
    CHECK_FALSE(params.saveVideo);
    CHECK(params.logDir == "./test-logs/");
    CHECK(params.videoStride == 7);
    CHECK(params.genomeAnalysisStride == 7);
    CHECK(params.updateGraphLogStride == 7);
    CHECK(params.genomeComparisonMethod == GenomeComparisonMethod::HammingBytes);
}

TEST_CASE_METHOD(ConfigFixture, "Configuration reading preserves assignment order and legacy INI syntax",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        # sizeX = 128
        size X = 16
        SiZeX = 24# use the later assignment
        size Y = 26
        saveVideo = f a l s e
        logDir = ./run = latest/# keep the equals sign
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);
    const Params &params = manager.getParamRef();

    CHECK(params.startup.sizeX == 24);
    CHECK(params.startup.sizeY == 26);
    CHECK_FALSE(params.saveVideo);
    CHECK(params.logDir == "./run=latest/");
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

    CHECK(params.startup.sizeX == 24);
    CHECK(params.startup.numThreads == 2);
    CHECK(params.pointMutationRate == 0.125);
    CHECK_FALSE(params.saveVideo);
    CHECK(params.startup.RNGSeed == 456);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager keeps its settings when the config file is missing",
                 "[Application][ParamManager]")
{
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    CHECK_NOTHROW(manager.updateFromConfigFile(0));
    CHECK(manager.getParamRef().startup.population == 3000);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager activates overrides at their configured generation",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        deletionRatio = 0.5
        deletionRatio@2 = 0.25
        deletionRatio@4 = 0.75
        deletionRatio@invalid = 1
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    const Params &params = manager.getParamRef();
    Grid grid;
    People people{grid};

    CHECK_FALSE(manager.reloadFromConfigFile(1, people));
    CHECK(params.deletionRatio == 0.5);

    CHECK(manager.reloadFromConfigFile(2, people));
    CHECK(params.deletionRatio == 0.25);
    CHECK_FALSE(manager.reloadFromConfigFile(2, people));

    CHECK_FALSE(manager.reloadFromConfigFile(3, people));
    CHECK(params.deletionRatio == 0.25);

    CHECK(manager.reloadFromConfigFile(4, people));
    CHECK(params.deletionRatio == 0.75);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager reports the final effective scheduled value",
                 "[Application][ParamManager][Reload]")
{
    writeConfig("stepsPerGeneration = 2\n");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);

    Grid grid;
    People people{grid};
    writeConfig(R"ini(
        stepsPerGeneration@1 = 3
        STEPSPERGENERATION = 4
        challenge@1 = 99
        population@1 = 100
    )ini");

    CHECK_FALSE(manager.reloadFromConfigFile(1, people));
    CHECK(manager.getParamRef().stepsPerGeneration == 4);
    CHECK(manager.getParamRef().challenge == 6);
    CHECK(manager.getParamRef().startup.population == 3000);
}

TEST_CASE_METHOD(ConfigFixture, "Altruism settings reload at the generation boundary",
                 "[Application][ParamManager][Altruism]")
{
    writeConfig(R"ini(
        altruismFirstKinGeneration = 5
        altruismSimilarityThreshold = 0.8
        altruismPassesPerSacrifice = 3
        altruismFirstKinGeneration@2 = 2
        altruismSimilarityThreshold@2 = 0
        altruismPassesPerSacrifice@2 = 4
        altruismFirstKinGeneration@3 = 0
        altruismSimilarityThreshold@3 = 1.01
        altruismPassesPerSacrifice@3 = 65536
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);
    const auto &settings = manager.getParamRef().altruism;
    CHECK(settings.firstKinGeneration == 5);
    CHECK(settings.similarityThreshold == 0.8f);
    CHECK(settings.passesPerSacrifice == 3);

    Grid grid;
    People people{grid};
    CHECK_FALSE(manager.reloadFromConfigFile(1, people));
    CHECK(manager.reloadFromConfigFile(2, people));
    CHECK_FALSE(manager.reloadFromConfigFile(3, people));
    CHECK(settings.firstKinGeneration == 2);
    CHECK(settings.similarityThreshold == 0.0f);
    CHECK(settings.passesPerSacrifice == 4);
}

TEST_CASE_METHOD(ConfigFixture, "Each startup setting ignores a scheduled change after initialization",
                 "[Application][ParamManager][Reload]")
{
    for (const auto *setting : {
             "sizeX@1 = 24", "sizeY@1 = 26", "population@1 = 100",
             "signalLayers@1 = 2", "numThreads@1 = 1", "deterministic@1 = true", "RNGSeed@1 = 999",
             "genomeInitialLengthMin@1 = 20", "genomeInitialLengthMax@1 = 32", "genomeMaxLength@1 = 500",
         }) {
        CAPTURE(setting);
        writeConfig(setting);
        ParamManager manager;
        manager.setDefaults();
        manager.registerConfigFile(config.c_str());

        const auto before = manager.getParamRef().startup;
        Grid grid;
        People people{grid};
        CHECK_FALSE(manager.reloadFromConfigFile(1, people));

        const auto &after = manager.getParamRef().startup;
        CHECK(after.sizeX == before.sizeX);
        CHECK(after.sizeY == before.sizeY);
        CHECK(after.population == before.population);
        CHECK(after.signalLayers == before.signalLayers);
        CHECK(after.numThreads == before.numThreads);
        CHECK(after.deterministic == before.deterministic);
        CHECK(after.RNGSeed == before.RNGSeed);
        CHECK(after.genomeInitialLengthMin == before.genomeInitialLengthMin);
        CHECK(after.genomeInitialLengthMax == before.genomeInitialLengthMax);
        CHECK(after.genomeMaxLength == before.genomeMaxLength);
    }
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager reads edits to the registered config file",
                 "[Application][ParamManager]")
{
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    const Params &params = manager.getParamRef();

    writeConfig("deletionRatio = 0.25\nvideoStride = 4\n");
    manager.updateFromConfigFile(0);
    CHECK(params.deletionRatio == 0.25);
    CHECK(params.videoStride == 4);

    writeConfig("deletionRatio = 0.75\n");
    manager.updateFromConfigFile(1);
    CHECK(params.deletionRatio == 0.75);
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
    CHECK(manager.getParamRef().startup.population == 31);
    CHECK(manager.getParamRef().startup.sizeX == 128);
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
    CHECK(manager.getParamRef().startup.RNGSeed == RANDOM_UINT_MAX);
    CHECK(manager.getParamRef().startup.population == 3000);
    CHECK(manager.getParamRef().startup.numThreads == 1);
}

TEST_CASE_METHOD(ConfigFixture, "ParamManager rejects empty or overflowing generation qualifiers",
                 "[Application][ParamManager]")
{
    writeConfig(R"ini(
        deletionRatio = 0.25
        deletionRatio@ = 0.5
        deletionRatio@4294967297 = 1
        deletionRatio@99999999999999999999999999999 = 1
        deletionRatio@2 = 0.75
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());

    Grid grid;
    People people{grid};
    CHECK_FALSE(manager.reloadFromConfigFile(1, people));
    CHECK(manager.getParamRef().deletionRatio == 0.25);
    CHECK(manager.reloadFromConfigFile(2, people));
    CHECK(manager.getParamRef().deletionRatio == 0.75);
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

TEST_CASE_METHOD(ConfigFixture, "Valid legacy keys are accepted alongside a scheduled setting",
                 "[Application][ParamManager][Reload]")
{
    writeConfig(R"ini(
        responsiveness = 0.4
        valenceSaturationMag = 0.5
        responsiveness@1 = 0.9
        valenceSaturationMag@1 = 1
        stepsPerGeneration@1 = 3
    )ini");

    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    Grid grid;
    People people{grid};

    struct ConsoleCapture {
        std::ostringstream output;
        std::streambuf *previous = std::cout.rdbuf(output.rdbuf());
        ~ConsoleCapture() { std::cout.rdbuf(previous); }
    };

    std::string diagnostics;
    bool changed;
    {
        ConsoleCapture capture;
        manager.updateFromConfigFile(0);
        changed = manager.reloadFromConfigFile(1, people);
        diagnostics = capture.output.str();
    }
    CHECK(diagnostics.find("Invalid param:") == std::string::npos);
    CHECK(changed);
    CHECK(manager.getParamRef().stepsPerGeneration == 3);
}

class RecordingOutput : public SimulationOutput {
public:
    using StepAndGeneration = std::pair<unsigned, unsigned>;
    using PopulationAndSampleCount = std::pair<unsigned, unsigned>;
    using GraphUpdate = std::pair<std::size_t, std::string>;

    struct Epoch {
        EpochLogEntry entry;
        unsigned firstIndividualAge;
        unsigned population;
        std::string logDir;
        bool mixedGenomeLengths;
    };

    void printSensorsActions() override { ++sensorActionReports; }

    void startWorld(const Grid &grid, const People &people) override
    {
        ++worldStarts;
        worldWidth = grid.sizeX();
        worldHeight = grid.sizeY();
        initialPopulation = people.populationSize();
        worldPeople = &people;
    }

    void reportInvalidSensorReading(Sensor, float) override {}

    void saveVideoFrame(unsigned step, unsigned generation, unsigned, unsigned) override
    {
        frames.emplace_back(step, generation);
    }

    void saveGenerationVideo(unsigned generation, const std::string &) override { videos.push_back(generation); }

    void updateGraphLog(const std::string &command) override
    {
        graphUpdates.emplace_back(epochs.size(), command);
    }

    bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir) override
    {
        const People &people = *worldPeople;
        const auto firstLength = people[1].genome->size();
        bool mixedGenomeLengths = false;
        const auto population = people.populationSize();
        for (unsigned index = 2; index <= population; ++index) {
            mixedGenomeLengths |= (people[index].genome->size() != firstLength);
        }
        epochs.push_back({entry, people[1].age, population, logDir, mixedGenomeLengths});
        return true;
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
    std::vector<GraphUpdate> graphUpdates;
    std::vector<Epoch> epochs;
    std::vector<PopulationAndSampleCount> samples;

private:
    const People *worldPeople = nullptr;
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
    run(simulation);

    CHECK(output.sensorActionReports == 1);
    CHECK(output.worldStarts == 1);
    CHECK(output.worldWidth == 16);
    CHECK(output.worldHeight == 12);
    CHECK(output.initialPopulation == 24);

    REQUIRE(output.epochs.size() == 4);
    for (unsigned generation = 0; generation < output.epochs.size(); ++generation) {
        CAPTURE(generation);
        const auto &epoch = output.epochs[generation];
        CHECK(epoch.entry.generation == generation);
        CHECK(epoch.entry.survivors > 0);
        CHECK(epoch.entry.survivors <= output.initialPopulation);
        CHECK(epoch.entry.murderCount == 0);
        CHECK(epoch.firstIndividualAge == 2);
    }

    const std::vector<RecordingOutput::PopulationAndSampleCount> expectedSamples{{24, 1}, {24, 1}, {24, 3}};
    CHECK(output.samples == expectedSamples);

    if (optionalOutputEnabled) {
        const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{{0, 0}, {1, 0}, {0, 2}, {1, 2}};
        CHECK(output.frames == expectedFrames);
        CHECK(output.videos == std::vector<unsigned>{0, 2});
        ParamManager defaults;
        defaults.setDefaults();
        const auto &command = defaults.getParamRef().graphLogUpdateCommand;
        CHECK_FALSE(command.empty());
        const std::vector<RecordingOutput::GraphUpdate> expectedGraphUpdates{
            {0, command}, {1, command}, {3, command},
        };
        CHECK(output.graphUpdates == expectedGraphUpdates);
    } else {
        CHECK(output.frames.empty());
        CHECK(output.videos.empty());
        CHECK(output.graphUpdates.empty());
    }
}

constexpr std::string_view regressionSettings = R"ini(
    sizeX = 16
    sizeY = 12
    population = 24
    stepsPerGeneration = 2
    maxGenerations = 3
    challenge = 7
    numThreads = 1
    deterministic = true
    RNGSeed = 12345
    saveVideo = false
    updateGraphLog = false
)ini";

TEST_CASE_METHOD(ConfigFixture, "Cooperative pause and single stepping wait for completed frames",
                 "[Application][Simulation][Commands]")
{
    using namespace std::chrono_literals;
    unsigned threads = 1;
    unsigned pauseAfterStep = 1;
    unsigned stepsToAdvance = 1;
    SECTION("One worker pauses within a generation and steps through rollover") {}
    SECTION("Four workers pause after rollover and step through the end of the run")
    {
        threads = 4;
        pauseAfterStep = 2;
        stepsToAdvance = 4;
    }
    writeConfig(std::string(regressionSettings) + "\nsaveVideo = true\nnumThreads = " + std::to_string(threads) + '\n');

    SimulationCommands commands;
    class PausingOutput final : public RecordingOutput {
    public:
        PausingOutput(SimulationCommands &commands, unsigned pauseAfterStep)
            : commands{commands}, pauseAfterStep{pauseAfterStep} {}

        void saveVideoFrame(unsigned, unsigned, unsigned, unsigned) override
        {
            if (steps.load() + 1 == pauseAfterStep) {
                auto result = commands.submit(SimulationCommand::Pause);
                queuedDuringStep = result.wait_for(0s) == std::future_status::timeout;
                pauseRequest.set_value(std::move(result));
            }
        }

        void publishLiveFrame(unsigned, unsigned, unsigned, unsigned, bool force) override
        {
            ++steps;
            forcedFrames += force;
        }

        SimulationCommands &commands;
        unsigned pauseAfterStep;
        std::atomic<unsigned> steps{0};
        unsigned forcedFrames = 0;
        bool queuedDuringStep = false;
        std::promise<std::future<CommandResult>> pauseRequest;
    } output{commands, pauseAfterStep};

    auto pauseRequest = output.pauseRequest.get_future();
    auto controller = std::async(std::launch::async, [&] {
        if (pauseRequest.wait_for(5s) != std::future_status::ready) {
            commands.close();
            return false;
        }
        auto pause = pauseRequest.get();
        if (pause.wait_for(5s) != std::future_status::ready || pause.get() != CommandResult::Paused) {
            commands.close();
            return false;
        }
        std::this_thread::sleep_for(30ms);
        const bool held = output.steps.load() == pauseAfterStep
            && output.epochs.size() == pauseAfterStep / 2;
        for (unsigned count = 1; count <= stepsToAdvance; ++count) {
            auto step = commands.submit(SimulationCommand::StepOnce);
            const auto expectedSteps = pauseAfterStep + count;
            const auto expectedResult = expectedSteps == 6 ? CommandResult::Finished : CommandResult::Paused;
            if (step.wait_for(5s) != std::future_status::ready || step.get() != expectedResult
                || output.steps.load() != expectedSteps || output.epochs.size() != expectedSteps / 2) {
                commands.close();
                return false;
            }
        }
        if (pauseAfterStep + stepsToAdvance == 6) {
            return held;
        }

        auto resume = commands.submit(SimulationCommand::Resume);
        if (resume.wait_for(5s) != std::future_status::ready) {
            commands.close();
            return false;
        }
        return resume.get() == CommandResult::Running && held;
    });

    Simulation simulation(output, &commands);
    run(simulation);
    CHECK(controller.get());
    CHECK(output.queuedDuringStep);
    CHECK(output.steps.load() == 6);
    CHECK(output.forcedFrames == 1 + stepsToAdvance);
    CHECK(output.epochs.size() == 3);
    CHECK(commands.submit(SimulationCommand::Pause).get() == CommandResult::Closed);
}

TEST_CASE_METHOD(ConfigFixture, "Cooperative Stop completes only the current step and closes the run",
                 "[Application][Simulation][Commands]")
{
    using namespace std::chrono_literals;
    unsigned threads = 1;
    unsigned stopAfterStep = 1;
    bool pauseFirst = false;
    SECTION("Stop during a step") {}
    SECTION("Stop during the last step of a generation with four workers")
    {
        threads = 4;
        stopAfterStep = 2;
    }
    SECTION("Stop while paused with four workers")
    {
        threads = 4;
        pauseFirst = true;
    }
    writeConfig(std::string(regressionSettings) + "\nsaveVideo = true\nnumThreads = " + std::to_string(threads) + '\n');

    SimulationCommands commands;
    class StoppingOutput final : public RecordingOutput {
    public:
        StoppingOutput(SimulationCommands &commands, unsigned stopAfterStep)
            : commands{commands}, stopAfterStep{stopAfterStep} {}

        void saveVideoFrame(unsigned, unsigned, unsigned, unsigned) override
        {
            if (steps + 1 == stopAfterStep) {
                stop = commands.submit(SimulationCommand::Stop);
                queuedDuringStep = stop->wait_for(0s) == std::future_status::timeout;
            }
        }

        void publishLiveFrame(unsigned, unsigned, unsigned, unsigned, bool force) override
        {
            ++steps;
            forcedFrames += force;
        }

        void finishRun(bool wasStopped) override { stopped = wasStopped; }

        SimulationCommands &commands;
        unsigned stopAfterStep;
        unsigned steps = 0;
        unsigned forcedFrames = 0;
        bool queuedDuringStep = false;
        bool stopped = false;
        std::optional<std::future<CommandResult>> stop;
    } output{commands, pauseFirst ? 0U : stopAfterStep};

    std::future<CommandResult> controller;
    if (pauseFirst) {
        controller = std::async(std::launch::async, [&commands, pause = commands.submit(SimulationCommand::Pause)]() mutable {
            if (pause.wait_for(5s) != std::future_status::ready || pause.get() != CommandResult::Paused) {
                commands.close();
                return CommandResult::Closed;
            }
            auto stop = commands.submit(SimulationCommand::Stop);
            if (stop.wait_for(5s) != std::future_status::ready) {
                commands.close();
                return CommandResult::Closed;
            }
            return stop.get();
        });
    }

    Simulation simulation(output, &commands);
    run(simulation);
    if (pauseFirst) {
        CHECK(controller.get() == CommandResult::Stopped);
    } else {
        REQUIRE(output.stop.has_value());
        CHECK(output.stop->get() == CommandResult::Stopped);
        CHECK(output.queuedDuringStep);
    }
    CHECK(output.stopped);
    CHECK(output.steps == stopAfterStep);
    CHECK(output.forcedFrames == 1);
    CHECK(output.epochs.size() == stopAfterStep / 2);
}

TEST_CASE_METHOD(ConfigFixture, "Live Altruism patches apply at the next step and overlay INI reloads",
                 "[Application][Simulation][Commands][Altruism]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        altruismPassesPerSacrifice@1 = 9
        altruismSimilarityThreshold@1 = 0.4
    )ini");

    SimulationCommands commands;
    const auto invalid = commands.submit(AltruismSettingsPatch{0, 0.5, 0}).get();
    CHECK(invalid.status == SettingsCommandResult::Status::Invalid);
    auto applied = commands.submit(AltruismSettingsPatch{20, std::nullopt, 3});

    class SettingsOutput final : public RecordingOutput {
    public:
        void recordAltruismSettings(const AltruismSettingsStatus &snapshot) override
        {
            snapshots.push_back(snapshot);
        }

        std::vector<AltruismSettingsStatus> snapshots;
    } output;
    Simulation simulation(output, &commands);
    run(simulation);

    const auto result = applied.get();
    REQUIRE(result.status == SettingsCommandResult::Status::Scheduled);
    CHECK(result.revision == 1);
    CHECK(result.effectiveAt.generation == 0);
    CHECK(result.effectiveAt.step == 1);
    REQUIRE(output.snapshots.size() == 3);
    CHECK(output.snapshots[0].revision == 0);
    CHECK(output.snapshots[0].values == AltruismSettings{});
    CHECK(output.snapshots[1].revision == 1);
    CHECK(output.snapshots[1].effectiveAt.step == 1);
    CHECK(output.snapshots[1].values == AltruismSettings{20, 0.7f, 3});
    CHECK(output.snapshots[2].revision == 1);
    CHECK(output.snapshots[2].effectiveAt.step == 1);
    CHECK(output.snapshots[2].values == AltruismSettings{20, 0.4f, 3});
}

class PopulationRecordingOutput final : public RecordingOutput {
public:
    struct Agent {
        Coord location;
        std::vector<Gene> genes;
        unsigned age;
        bool alive;

        bool operator==(const Agent &other) const
        {
            return location == other.location && genes == other.genes && age == other.age && alive == other.alive;
        }
    };

    void startWorld(const Grid &grid, const People &people) override
    {
        RecordingOutput::startWorld(grid, people);
        population = &people;
    }

    bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir) override
    {
        std::vector<Agent> agents;
        for (unsigned index = 1; index <= population->populationSize(); ++index) {
            const auto &individual = (*population)[index];
            agents.push_back({individual.loc, individual.genome->genes(), individual.age, individual.alive});
        }
        generations.push_back(std::move(agents));
        teamSizes.push_back(omp_get_num_threads());
        return RecordingOutput::appendEpochLog(entry, logDir);
    }

    std::vector<std::vector<Agent>> generations;
    std::vector<int> teamSizes;

private:
    const People *population = nullptr;
};

TEST_CASE_METHOD(ConfigFixture, "All four workers use the reloaded generation step count",
                 "[Application][Simulation][Reload]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        numThreads = 4
        stepsPerGeneration@1 = 4
        stepsPerGeneration@2 = 3
    )ini");

    PopulationRecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    CHECK(output.teamSizes == std::vector<int>{4, 4, 4});
    const std::vector<unsigned> expectedAges{2, 4, 3};
    REQUIRE(output.generations.size() == expectedAges.size());
    for (std::size_t generation = 0; generation < expectedAges.size(); ++generation) {
        CAPTURE(generation);
        REQUIRE(output.generations[generation].size() == 24);
        for (const auto &agent : output.generations[generation]) {
            CHECK(agent.alive);
            CHECK(agent.age == expectedAges[generation]);
        }
    }
}

TEST_CASE_METHOD(ConfigFixture, "Only the startup RNG settings change the seeded population",
                 "[Application][Simulation][Reload]")
{
    const auto capturePopulation = [this](const std::string &settings) {
        writeConfig(settings);
        PopulationRecordingOutput output;
        Simulation simulation(output);
        run(simulation);
        return output.generations;
    };

    const std::string settings(regressionSettings);
    const auto baseline = capturePopulation(settings);
    REQUIRE(baseline.size() == 3);
    const auto scheduled = capturePopulation(settings + R"ini(
        RNGSeed@1 = 999
        deterministic@1 = false
    )ini");
    CHECK(scheduled == baseline);

    const auto differentStartupSeed = capturePopulation(settings + "\nRNGSeed = 999\n");
    REQUIRE(differentStartupSeed.size() == 3);
    CHECK(differentStartupSeed.front() != baseline.front());
}

TEST_CASE_METHOD(ConfigFixture, "Simulation ignores a scheduled population increase but applies safe reloads",
                 "[Application][Simulation][Reload]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        population@1 = 100
        sizeX@1 = 20
        numThreads@1 = 4
        stepsPerGeneration@1 = 3
    )ini");

    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.worldStarts == 1);
    CHECK(output.initialPopulation == 24);
    CHECK(output.worldWidth == 16);
    REQUIRE(output.epochs.size() == 3);
    CHECK(output.epochs[0].firstIndividualAge == 2);
    CHECK(output.epochs[1].firstIndividualAge == 3);
    CHECK(output.epochs[2].firstIndividualAge == 3);
    for (const auto &epoch : output.epochs) {
        CAPTURE(epoch.entry.generation);
        CHECK(epoch.population == 24);
        CHECK(epoch.entry.survivors <= 24);
    }
}

TEST_CASE_METHOD(ConfigFixture, "Simulation rejects variable genome lengths with Hamming before creating the world",
                 "[Application][Simulation][GenomeComparison]")
{
    std::string settings(regressionSettings);
    SECTION("Hamming Bits with unequal initial lengths")
    {
        settings += "\ngenomeInitialLengthMin = 12\ngenomeInitialLengthMax = 16\n";
    }
    SECTION("Hamming Bytes with unequal initial lengths")
    {
        settings += "\ngenomeInitialLengthMin = 12\ngenomeInitialLengthMax = 16\ngenomeComparisonMethod = 2\n";
    }
    SECTION("Hamming Bits with length-changing mutations")
    {
        settings += "\ngeneInsertionDeletionRate = 0.25\n";
    }
    writeConfig(settings);

    RecordingOutput output;
    Simulation simulation(output);
    CHECK_THROWS_AS(run(simulation), std::invalid_argument);
    CHECK(output.worldStarts == 0);
    CHECK(output.epochs.empty());
}

TEST_CASE_METHOD(ConfigFixture, "Simulation runs and reports diversity with Jaro-Winkler and mixed-length genomes",
                 "[Application][Simulation][GenomeComparison]")
{
    const std::string jaroWinklerSettings = std::string(regressionSettings) + R"ini(
        genomeInitialLengthMin = 12
        genomeInitialLengthMax = 16
        genomeComparisonMethod = 0
    )ini";
    writeConfig(jaroWinklerSettings);
    RecordingOutput reference;
    Simulation referenceSimulation(reference);
    REQUIRE_NOTHROW(run(referenceSimulation));

    writeConfig(jaroWinklerSettings + "\ngenomeComparisonMethod@1 = 1\n");

    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.epochs.size() == 3);
    CHECK(output.epochs.front().mixedGenomeLengths);
    CHECK(output.epochs.front().entry.geneticDiversity > 0.0f);
    for (const auto &epoch : output.epochs) {
        CAPTURE(epoch.entry.generation);
        CHECK(epoch.entry.geneticDiversity >= 0.0f);
        CHECK(epoch.entry.geneticDiversity <= 1.0f);
        CHECK(epoch.entry.averageGenomeLength >= 12.0f);
        CHECK(epoch.entry.averageGenomeLength <= 16.0f);
        REQUIRE(epoch.entry.generation < reference.epochs.size());
        CHECK(epoch.entry.geneticDiversity == reference.epochs[epoch.entry.generation].entry.geneticDiversity);
    }
}

TEST_CASE_METHOD(ConfigFixture, "A scheduled Hamming switch depends on the lengths of the existing genomes",
                 "[Application][ParamManager][GenomeComparison][Reload]")
{
    writeConfig(R"ini(
        population = 2
        genomeComparisonMethod = 0
        genomeComparisonMethod@1 = 1
    )ini");
    ParamManager manager;
    manager.setDefaults();
    manager.registerConfigFile(config.c_str());
    manager.updateFromConfigFile(0);
    manager.checkParameters();

    Grid grid;
    People people(grid);
    people.init(manager.getParamRef().startup.population);
    people[1].genome = std::make_shared<Genome>();
    people[2].genome = std::make_shared<Genome>();
    const Gene gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192};
    people[1].genome->add(gene);
    people[2].genome->add(gene);

    SECTION("An equal-length population can switch")
    {
        CHECK(manager.reloadFromConfigFile(1, people));
        CHECK(manager.getParamRef().genomeComparisonMethod == GenomeComparisonMethod::HammingBits);
    }
    SECTION("A mixed-length population keeps Jaro-Winkler")
    {
        people[2].genome->add(gene);
        CHECK_FALSE(manager.reloadFromConfigFile(1, people));
        CHECK(manager.getParamRef().genomeComparisonMethod == GenomeComparisonMethod::JaroWinkler);
    }
}

TEST_CASE("WorldBuilder fills exactly the cells available after placing barriers",
          "[Application][WorldBuilder][Capacity]")
{
    Grid grid;
    grid.init(4, 4);
    Signals signals{grid};
    signals.init(1);
    People people{grid};
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    WorldBuilder builder{grid, signals, people};
    const WorldBuilder::Settings settings{
        GridBuilder::vertical_bar, 4, 4, 8, 0.0, 0.0, 0.5, false, false, 7, 4,
    };

    SECTION("Ten agents fit in the ten available cells")
    {
        people.init(10);
        REQUIRE_NOTHROW(builder.buildPopulation(settings, generator, {}));
        CHECK(grid.getBarrierLocations().size() == 6);
        CHECK(grid.countEmptyCells() == 0);

        for (uint16_t index = 1; index <= people.populationSize(); ++index) {
            CAPTURE(index);
            const auto &individual = people[index];
            REQUIRE(individual.alive);
            REQUIRE(grid.isInBounds(individual.loc));
            CHECK(grid.at(individual.loc) == index);
            CHECK(people.findIndividual(individual.loc) == &individual);
        }
    }

    SECTION("An eleventh agent exceeds the capacity")
    {
        people.init(11);
        CHECK_THROWS_WITH(builder.buildPopulation(settings, generator, {}),
                          Catch::Matchers::ContainsSubstring("Population 11 exceeds the 10 available cells"));
        CHECK(grid.getBarrierLocations().size() == 6);
        CHECK(grid.countEmptyCells() == 10);
    }
}

TEST_CASE_METHOD(ConfigFixture, "Simulation can fill every available cell",
                 "[Application][Simulation][Capacity]")
{
    std::string settings = std::string(regressionSettings) + "\nsizeX = 4\nsizeY = 4\n";
    unsigned population = 16;
    SECTION("All sixteen cells are available without barriers")
    {
        settings += "\nbarrierType = 0\npopulation = 16\n";
    }
    SECTION("A vertical barrier leaves ten cells available")
    {
        settings += "\nbarrierType = 1\npopulation = 10\n";
        population = 10;
    }
    writeConfig(settings);

    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));
    REQUIRE(output.epochs.size() == 3);
    CHECK(output.initialPopulation == population);
    for (const auto &epoch : output.epochs) {
        CHECK(epoch.population == population);
        CHECK(epoch.entry.survivors > 0);
    }
}

TEST_CASE_METHOD(ConfigFixture, "Simulation rejects an overfull initial world",
                 "[Application][Simulation][Capacity]")
{
    std::string settings = std::string(regressionSettings) + "\nsizeX = 4\nsizeY = 4\n";
    std::string error;
    SECTION("The population exceeds the whole grid")
    {
        settings += "\nbarrierType = 0\npopulation = 17\n";
        error = "Population 17 exceeds the 16 available cells";
    }
    SECTION("The population fits only if the barrier cells are counted")
    {
        settings += "\nbarrierType = 1\npopulation = 11\n";
        error = "Population 11 exceeds the 10 available cells";
    }
    writeConfig(settings);

    RecordingOutput output;
    Simulation simulation(output);
    CHECK_THROWS_WITH(run(simulation), Catch::Matchers::ContainsSubstring(error));
    CHECK(output.epochs.empty());
}

TEST_CASE_METHOD(ConfigFixture, "The rebuilt world uses scheduled barrier and newborn settings",
                 "[Application][Simulation][WorldBuilder][Reload]")
{
    class WorldRecordingOutput final : public RecordingOutput {
    public:
        struct RebuiltWorld {
            std::size_t barrierCount;
            bool hasCenterBarrier;
            std::vector<unsigned> probeDistances;
        };

        void startWorld(const Grid &grid, const People &people) override
        {
            RecordingOutput::startWorld(grid, people);
            worldGrid = &grid;
        }

        void displaySampleGenomes(const People &people, unsigned population, unsigned count) override
        {
            RecordingOutput::displaySampleGenomes(people, population, count);
            RebuiltWorld snapshot{worldGrid->getBarrierLocations().size(), worldGrid->isBarrierAt({8, 6}), {}};
            for (uint16_t index = 1; index <= people.populationSize(); ++index) {
                snapshot.probeDistances.push_back(people[index].longProbeDist);
            }
            rebuiltWorlds.push_back(std::move(snapshot));
        }

        std::vector<RebuiltWorld> rebuiltWorlds;

    private:
        const Grid *worldGrid = nullptr;
    };

    writeConfig(std::string(regressionSettings) + R"ini(
        genomeAnalysisStride = 1
        barrierType = 0
        barrierType@2 = 1
        longProbeDistance = 5
        longProbeDistance@2 = 9
    )ini");

    WorldRecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));
    REQUIRE(output.rebuiltWorlds.size() == 4); // One rebuild per epoch, then the final report.

    const auto &generationOne = output.rebuiltWorlds[0];
    CHECK(generationOne.barrierCount == 0);
    CHECK_FALSE(generationOne.hasCenterBarrier);
    CHECK(generationOne.probeDistances == std::vector<unsigned>(24, 5));

    const auto &generationTwo = output.rebuiltWorlds[1];
    CHECK(generationTwo.barrierCount == 14);
    CHECK(generationTwo.hasCenterBarrier);
    CHECK(generationTwo.probeDistances == std::vector<unsigned>(24, 9));
}

TEST_CASE_METHOD(ConfigFixture, "A scheduled barrier can make the next generation too crowded",
                 "[Application][Simulation][Capacity][Reload]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        sizeX = 4
        sizeY = 4
        population = 16
        barrierType = 0
        barrierType@1 = 1
        numThreads = 4
    )ini");

    RecordingOutput output;
    Simulation simulation(output);
    CHECK_THROWS_WITH(run(simulation), Catch::Matchers::ContainsSubstring(
        "Population 16 exceeds the 10 available cells"));
    REQUIRE(output.epochs.size() == 1);
    CHECK(output.epochs.front().entry.generation == 0);
}

TEST_CASE_METHOD(ConfigFixture, "Simulation rejects zero signal layers before creating the world",
                 "[Application][Simulation][Signals]")
{
    writeConfig(std::string(regressionSettings) + "\nsignalLayers = 0\n");
    RecordingOutput output;
    Simulation simulation(output);

    CHECK_THROWS_WITH(run(simulation), Catch::Matchers::ContainsSubstring("signalLayers must be at least 1"));
    CHECK(output.worldStarts == 0);
}

TEST_CASE_METHOD(ConfigFixture, "Simulation rejects invalid genome settings before creating the world",
                 "[Application][Simulation][GenomeComparison]")
{
    std::string settings(regressionSettings);
    std::string error;
    SECTION("The comparison method does not exist")
    {
        settings += "\ngenomeComparisonMethod = 99\n";
        error = "genomeComparisonMethod must be 0";
    }
    SECTION("The initial genome length range is reversed")
    {
        settings += "\ngenomeComparisonMethod = 0\ngenomeInitialLengthMin = 16\ngenomeInitialLengthMax = 12\n";
        error = "genomeInitialLengthMin must not exceed genomeInitialLengthMax";
    }
    SECTION("The initial length exceeds the genome length limit")
    {
        settings += "\ngenomeMaxLength = 23\n";
        error = "genomeInitialLengthMax must not exceed genomeMaxLength";
    }
    writeConfig(settings);

    RecordingOutput output;
    Simulation simulation(output);
    CHECK_THROWS_WITH(run(simulation), Catch::Matchers::ContainsSubstring(error));
    CHECK(output.worldStarts == 0);
}

TEST_CASE_METHOD(ConfigFixture, "Simulation reports an unknown challenge before creating the world",
                 "[Application][Simulation][ChallengeConfig]")
{
    writeConfig(std::string(regressionSettings) + "\nchallenge = 99\n");
    RecordingOutput output;
    Simulation simulation(output);

    CHECK_THROWS_WITH(run(simulation), Catch::Matchers::ContainsSubstring("Unsupported challenge 99"));
    CHECK(output.worldStarts == 0);
}

TEST_CASE_METHOD(ConfigFixture, "Simulation keeps the active challenge when a scheduled challenge is invalid",
                 "[Application][Simulation][ChallengeConfig][Reload]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        challenge@1 = 99
        challenge@2 = 40
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.epochs.size() == 3);
    // The migration challenge admits everyone. The center challenge admits a subset.
    CHECK(output.epochs[0].entry.survivors == output.initialPopulation);
    CHECK(output.epochs[1].entry.survivors < output.initialPopulation);
    CHECK(output.epochs[2].entry.survivors < output.initialPopulation);
}

TEST_CASE_METHOD(ConfigFixture, "Epoch logging receives settings reloaded at the generation boundary",
                 "[Application][Simulation][EpochLog][Reload]")
{
    const std::string initialSettings = std::string(regressionSettings) + R"ini(
        logDir = initial-logs
        genomeComparisonMethod = 1
    )ini";
    writeConfig(initialSettings);
    RecordingOutput reference;
    Simulation referenceSimulation(reference);
    REQUIRE_NOTHROW(run(referenceSimulation));
    REQUIRE(reference.epochs.size() == 3);

    writeConfig(initialSettings + R"ini(
        logDir@2 = reloaded-logs
        genomeComparisonMethod@2 = 2
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.epochs.size() == 3);
    CHECK(output.epochs[0].logDir == "initial-logs");
    CHECK(output.epochs[0].entry.geneticDiversity == reference.epochs[0].entry.geneticDiversity);
    for (unsigned index : {1U, 2U}) {
        CAPTURE(index);
        CHECK(output.epochs[index].logDir == "reloaded-logs");
        CHECK(output.epochs[index].entry.geneticDiversity > reference.epochs[index].entry.geneticDiversity);
    }
}

TEST_CASE("VideoSchedule includes both ends of startup and scheduled recording windows",
          "[Application][VideoSchedule]")
{
    VideoSchedule schedule;
    const VideoSchedule::Settings settings{true, 50, 2};
    schedule.recordScheduledChange(10);

    CHECK(schedule.shouldRecord(0, settings));
    CHECK(schedule.shouldRecord(2, settings));
    CHECK_FALSE(schedule.shouldRecord(3, settings));
    CHECK_FALSE(schedule.shouldRecord(9, settings));
    CHECK(schedule.shouldRecord(10, settings));
    CHECK(schedule.shouldRecord(12, settings));
    CHECK_FALSE(schedule.shouldRecord(13, settings));
    CHECK(schedule.shouldRecord(50, settings));
}

TEST_CASE("Resetting VideoSchedule clears the last scheduled change",
          "[Application][VideoSchedule]")
{
    VideoSchedule schedule;
    const VideoSchedule::Settings settings{true, 50, 2};
    schedule.recordScheduledChange(10);
    REQUIRE(schedule.shouldRecord(11, settings));

    schedule.reset();
    CHECK_FALSE(schedule.shouldRecord(11, settings));
    CHECK(schedule.shouldRecord(0, settings));
    CHECK(schedule.shouldRecord(2, settings));
    CHECK(schedule.shouldRecord(50, settings));
}

TEST_CASE_METHOD(ConfigFixture, "An extinction restart clears the recording window from the previous run",
                 "[Application][Simulation][VideoSchedule]")
{
    class RestartRecordingOutput final : public RecordingOutput {
    public:
        RestartRecordingOutput(const std::string &config, const std::string &restartSettings)
            : config{config}, restartSettings{restartSettings}
        {
        }

        bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir) override
        {
            if (entry.survivors == 0) {
                if (restarted) {
                    throw std::invalid_argument("Unexpected second extinction");
                }
                std::ofstream settings(config);
                settings << restartSettings;
                settings.close();
                if (!settings) {
                    throw std::invalid_argument("Could not write restart config");
                }
                restarted = true;
            }
            return RecordingOutput::appendEpochLog(entry, logDir);
        }

        bool restarted = false;

    private:
        const std::string &config;
        const std::string &restartSettings;
    };

    const std::string restartSettings = std::string(regressionSettings) + R"ini(
        maxGenerations = 8
        barrierType = 0
        saveVideo = true
        videoStride = 50
        videoSaveFirstFrames = 1
    )ini";
    // With no barriers, the near-barrier challenge leaves no eligible parents.
    writeConfig(restartSettings + "\nchallenge@4 = 14\n");

    RestartRecordingOutput output(config, restartSettings);
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));
    REQUIRE(output.restarted);
    REQUIRE(output.epochs.size() == 12);
    CHECK(output.epochs[3].entry.generation == 3);
    CHECK(output.epochs[3].entry.survivors == 0);
    CHECK(output.epochs[4].entry.generation == 0);
    CHECK(output.videos == std::vector<unsigned>{0, 1, 0, 1});
}

TEST_CASE_METHOD(ConfigFixture, "A zero video window follows only the stride after a reload",
                 "[Application][Simulation][VideoSchedule]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        saveVideo = true
        videoStride = 2
        videoSaveFirstFrames = 0
        stepsPerGeneration@1 = 3
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    CHECK(output.videos == std::vector<unsigned>{0, 2});
    const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{
        {0, 0}, {1, 0}, {0, 2}, {1, 2}, {2, 2},
    };
    CHECK(output.frames == expectedFrames);
}

TEST_CASE_METHOD(ConfigFixture, "A positive video window includes startup and follows configuration changes",
                 "[Application][Simulation][VideoSchedule]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        saveVideo = true
        maxGenerations = 7
        videoStride = 10
        videoSaveFirstFrames = 1
        stepsPerGeneration@4 = 3
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    CHECK(output.videos == std::vector<unsigned>{0, 1, 4, 5});
    const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{
        {0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 4}, {1, 4}, {2, 4}, {0, 5}, {1, 5}, {2, 5},
    };
    CHECK(output.frames == expectedFrames);
}

TEST_CASE_METHOD(ConfigFixture, "Startup RNG settings and legacy keys leave the video window alone",
                 "[Application][Simulation][VideoSchedule][Reload]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        saveVideo = true
        maxGenerations = 8
        videoStride = 50
        videoSaveFirstFrames = 1
        RNGSeed@2 = 999
        deterministic@3 = false
        responsiveness@4 = 0.9
        valenceSaturationMag@5 = 1
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.epochs.size() == 8);
    CHECK(output.videos == std::vector<unsigned>{0, 1});
    const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    CHECK(output.frames == expectedFrames);
}

TEST_CASE_METHOD(ConfigFixture, "Rejected and unchanged scheduled settings leave the video window alone",
                 "[Application][Simulation][VideoSchedule]")
{
    writeConfig(std::string(regressionSettings) + R"ini(
        saveVideo = true
        maxGenerations = 11
        videoStride = 20
        videoSaveFirstFrames = 1
        stepsPerGeneration@3 = 2
        population@4 = 100
        challenge@6 = 99
        numThreads@7 = invalid
        stepsPerGeneration@8 = 3
        population@8 = 100
    )ini");
    RecordingOutput output;
    Simulation simulation(output);
    REQUIRE_NOTHROW(run(simulation));

    REQUIRE(output.epochs.size() == 11);
    CHECK(output.videos == std::vector<unsigned>{0, 1, 8, 9});
    const std::vector<RecordingOutput::StepAndGeneration> expectedFrames{
        {0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 8}, {1, 8}, {2, 8}, {0, 9}, {1, 9}, {2, 9},
    };
    CHECK(output.frames == expectedFrames);
}

} // namespace
} // namespace BS
