#include "analysis.h"
#include "imageWriter.h"
#include "paramManager.h"
#include "simulation.h"
#include "simulationPresentation.h"
#include "support/temporaryDirectory.h"

#include "../../common/include/grid.h"
#include "../../domain/include/people.h"
#include "../../domain/include/signals.h"

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace BS {
namespace {

class ConsoleCapture {
public:
    ~ConsoleCapture()
    {
        std::cout.rdbuf(previous);
        std::cout.flags(flags);
        std::cout.fill(fill);
    }

    std::string text() const { return output.str(); }

private:
    std::ostringstream output;
    std::ios::fmtflags flags = std::cout.flags();
    char fill = std::cout.fill();
    std::streambuf *previous = std::cout.rdbuf(output.rdbuf());
};

class PresentationFixture {
public:
    PresentationFixture()
    {
        ParamManager defaults;
        defaults.setDefaults();
        params = defaults.getParamRef();
        params.startup.sizeX = 8;
        params.startup.sizeY = 6;
        params.startup.population = 3;
        params.logDir = directory.path().string();
        params.imageDir = params.logDir;
        grid.init(params.startup.sizeX, params.startup.sizeY);
        people.init(params.startup.population);

        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
        for (uint16_t index = 1; index <= params.startup.population; ++index) {
            const Coord loc{static_cast<int16_t>(index), 2};
            people[index].initialize(index, loc, genome, Dir{Compass::N}, 4, 4);
            REQUIRE(grid.set(loc, index));
        }
        REQUIRE(grid.setBarrier({5, 3}));
    }

    Test::TemporaryDirectory directory{"biosim4-presentation-"};
    Params params;
    Grid grid;
    People people{grid};
    SimulationPresentation presentation;
};

TEST_CASE("SimulationPresentation lists capabilities and names the invalid sensor", "[Presentation][SimulationPresentation]")
{
    SimulationPresentation presentation;
    std::string output;
    {
        ConsoleCapture capture;
        presentation.printSensorsActions();
        presentation.reportInvalidSensorReading(LOC_X, 42.0f);
        output = capture.text();
    }

    CHECK(output.find("Sensors:\n") != std::string::npos);
    CHECK(output.find("  loc X\n") != std::string::npos);
    CHECK(output.find("Actions:\n") != std::string::npos);
    CHECK(output.find("  move Y\n") != std::string::npos);
    CHECK(output.find("sensorVal=42 for loc X\n") != std::string::npos);
}

TEST_CASE_METHOD(PresentationFixture, "SimulationPresentation samples living genomes and counts their wiring",
                 "[Presentation][SimulationPresentation]")
{
    people[1].alive = false;
    std::string output;
    {
        ConsoleCapture capture;
        presentation.displaySampleGenomes(people, params.startup.population, 1);
        output = capture.text();
    }

    CHECK(output.find("Individual ID 1\n") == std::string::npos);
    CHECK(output.find("Individual ID 2\n") != std::string::npos);
    CHECK(output.find("Individual ID 3\n") == std::string::npos);
    CHECK(output.find("Lx MvY 8192\n") != std::string::npos);
    CHECK(output.find("Sensors in use:\n  2 - loc X\n") != std::string::npos);
    CHECK(output.find("Actions in use:\n  2 - move Y\n") != std::string::npos);
}

TEST_CASE_METHOD(PresentationFixture, "SimulationPresentation resets and appends epoch logs",
                 "[Presentation][SimulationPresentation]")
{
    const auto log = directory.path() / "epoch-log.txt";
    {
        std::ofstream previous(log);
        previous << "old run\n";
        previous.close();
        REQUIRE(previous.good());
    }
    REQUIRE(presentation.appendEpochLog({0, 3, 0, 0.0f, 1.0f}, params.logDir));
    REQUIRE(presentation.appendEpochLog({1, 2, 1, 0.0f, 1.0f}, params.logDir));

    std::ifstream report(log);
    std::string line;
    REQUIRE(static_cast<bool>(std::getline(report, line)));
    CHECK(line == "0 3 0 1 0");
    REQUIRE(static_cast<bool>(std::getline(report, line)));
    CHECK(line == "1 2 0 1 1");
    CHECK_FALSE(static_cast<bool>(std::getline(report, line)));
}

TEST_CASE_METHOD(PresentationFixture, "Epoch logs preserve the fractional mean genome length",
                 "[Presentation][SimulationPresentation][EpochLog]")
{
    REQUIRE(presentation.appendEpochLog({0, 2, 0, 0.25f, 1.53f}, params.logDir));

    std::ifstream report(directory.path() / "epoch-log.txt");
    unsigned generation, survivors, murders;
    double diversity, averageLength;
    REQUIRE(static_cast<bool>(report >> generation >> survivors >> diversity >> averageLength >> murders));
    CHECK(generation == 0);
    CHECK(survivors == 2);
    CHECK(diversity == Catch::Approx(0.25));
    CHECK(averageLength == Catch::Approx(1.53));
    CHECK(murders == 0);
}

TEST_CASE_METHOD(PresentationFixture, "ImageWriter skips empty generations and discards reset frames",
                 "[Presentation][ImageWriter]")
{
    ImageWriter writer(grid, people);
    writer.saveGenerationVideo(3, params.imageDir);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000003.avi"));

    REQUIRE(writer.saveVideoFrameSync(params.displayScale, params.agentSize));
    writer.startNewGeneration();
    writer.saveGenerationVideo(4, params.imageDir);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000004.avi"));
}

TEST_CASE_METHOD(PresentationFixture, "SimulationPresentation writes a generation video and clears its frames",
                 "[Presentation][SimulationPresentation][ImageWriter][Video]")
{
    // Configuration can differ from the size of the grid being rendered.
    params.startup.sizeX = 4;
    params.startup.sizeY = 4;
    presentation.startWorld(grid, people);
    presentation.saveVideoFrame(0, 7, params.displayScale, params.agentSize);
    presentation.saveVideoFrame(1, 7, params.displayScale, params.agentSize);
    presentation.saveGenerationVideo(7, params.imageDir);

    const auto video = directory.path() / "gen-000007.avi";
    REQUIRE(std::filesystem::is_regular_file(video));
    cv::VideoCapture capture(video.string());
    REQUIRE(capture.isOpened());

    cv::Mat frame;
    for (unsigned index = 0; index < 2; ++index) {
        CAPTURE(index);
        REQUIRE(capture.read(frame));
        CHECK(frame.cols == static_cast<int>(grid.sizeX() * params.displayScale));
        CHECK(frame.rows == static_cast<int>(grid.sizeY() * params.displayScale));
    }
    CHECK_FALSE(capture.read(frame));
    capture.release();

    presentation.saveGenerationVideo(8, params.imageDir);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000008.avi"));
}

TEST_CASE_METHOD(PresentationFixture, "Live status refers to the completed frame and reports normal completion",
                 "[Presentation][LiveViewer]")
{
    const auto liveDirectory = directory.path() / "frames";
    SimulationPresentation livePresentation{liveDirectory};
    livePresentation.startWorld(grid, people);

    const auto readStatus = [&] {
        std::ifstream status(liveDirectory / "status.json");
        REQUIRE(status.is_open());
        std::ostringstream contents;
        contents << status.rdbuf();
        return contents.str();
    };
    const auto initial = readStatus();
    CHECK(initial.find("\"state\":\"running\"") != std::string::npos);
    CHECK(initial.find("\"frame\":null") != std::string::npos);
    CHECK(initial.find("\"generationStats\":null") != std::string::npos);

    livePresentation.publishLiveFrame(3, 7, 4, 2);
    const auto running = readStatus();
    CHECK(running.find("\"sequence\":1,\"generation\":3,\"step\":7") != std::string::npos);
    const std::string urlPrefix = "\"url\":\"/frames/";
    const auto url = running.find(urlPrefix);
    REQUIRE(url != std::string::npos);
    const auto fileStart = url + urlPrefix.size();
    const auto file = liveDirectory / running.substr(fileStart, running.find('"', fileStart) - fileStart);
    const auto frame = cv::imread(file.string());
    REQUIRE_FALSE(frame.empty());
    CHECK(frame.cols == 4 * grid.sizeX());
    CHECK(frame.rows == 4 * grid.sizeY());
    CHECK(std::filesystem::exists(liveDirectory / "latest.jpg"));
    CHECK_FALSE(std::filesystem::exists(liveDirectory / "status.tmp.json"));

    REQUIRE(livePresentation.appendEpochLog({3, 2, 0, 0.25f, 1.5f}, params.logDir));
    const auto generation = readStatus();
    CHECK(generation.find("\"generationStats\":{\"generation\":3,\"geneticDiversity\":0.25,"
                          "\"averageGenomeLength\":1.5}") != std::string::npos);
    CHECK(generation.find(file.filename().string()) != std::string::npos);

    livePresentation.finishRun();
    const auto finished = readStatus();
    CHECK(finished.find("\"state\":\"finished\"") != std::string::npos);
    CHECK(finished.find(file.filename().string()) != std::string::npos);
    CHECK(finished.find("\"geneticDiversity\":0.25") != std::string::npos);

    livePresentation.startWorld(grid, people);
    CHECK(readStatus().find("\"frame\":null") != std::string::npos);
    livePresentation.publishLiveFrame(0, 0, 6, 2);
    CHECK_FALSE(std::filesystem::exists(file));
    const auto restarted = readStatus();
    CHECK(restarted.find("\"sequence\":1,\"generation\":0,\"step\":0") != std::string::npos);
    CHECK(restarted.find(file.filename().string()) == std::string::npos);
    CHECK(restarted.find("\"generationStats\":null") != std::string::npos);
    const auto latest = cv::imread((liveDirectory / "latest.jpg").string());
    REQUIRE_FALSE(latest.empty());
    CHECK(latest.cols == 6 * grid.sizeX());
    CHECK(latest.rows == 6 * grid.sizeY());

    livePresentation.finishRun(/*stopped=*/true);
    const auto stopped = readStatus();
    CHECK(stopped.find("\"state\":\"stopped\"") != std::string::npos);
    const auto restartedUrl = restarted.find(urlPrefix);
    REQUIRE(restartedUrl != std::string::npos);
    const auto restartedFileStart = restartedUrl + urlPrefix.size();
    const auto restartedFile = restarted.substr(restartedFileStart, restarted.find('"', restartedFileStart) - restartedFileStart);
    CHECK(stopped.find(restartedFile) != std::string::npos);
    CHECK(std::filesystem::is_regular_file(liveDirectory / restartedFile));

    livePresentation.saveGenerationVideo(0, params.imageDir);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000000.avi"));
}

TEST_CASE("Video output uses the display scale and directory of each generation",
          "[Presentation][SimulationPresentation][Video][Reload]")
{
    Test::TemporaryDirectory directory{"biosim4-video-reload-"};
    const auto initialImages = directory.path() / "initial";
    const auto reloadedImages = directory.path() / "reloaded";
    std::filesystem::create_directory(initialImages);
    std::filesystem::create_directory(reloadedImages);

    auto config = (directory.path() / "simulation.ini").string();
    {
        std::ofstream settings(config);
        settings << R"ini(
            sizeX = 16
            sizeY = 12
            population = 24
            stepsPerGeneration = 2
            maxGenerations = 3
            numThreads = 1
            deterministic = true
            RNGSeed = 12345
            challenge = 7
            updateGraphLog = false
            saveVideo = true
            videoStride = 1
            displayScale = 4
            displayScale@1 = 6
        )ini"
                 << "logDir = " << directory.path().string() << '\n'
                 << "imageDir = " << initialImages.string() << '\n'
                 << "imageDir@1 = " << reloadedImages.string() << '\n';
        REQUIRE(settings.good());
    }

    SimulationPresentation presentation;
    Simulation simulation(presentation);
    char program[] = "biosim4";
    char *argv[] = {program, config.data()};
    simulation.run(2, argv);

    CHECK_FALSE(std::filesystem::exists(reloadedImages / "gen-000000.avi"));
    CHECK_FALSE(std::filesystem::exists(initialImages / "gen-000001.avi"));
    for (const auto &[file, scale] : {
             std::pair{initialImages / "gen-000000.avi", 4},
             std::pair{reloadedImages / "gen-000001.avi", 6},
             std::pair{reloadedImages / "gen-000002.avi", 6},
         }) {
        CAPTURE(file);
        REQUIRE(std::filesystem::is_regular_file(file));
        cv::VideoCapture capture(file.string());
        cv::Mat frame;
        for (int step = 0; step < 2; ++step) {
            CAPTURE(step);
            REQUIRE(capture.read(frame));
            CHECK(frame.cols == 16 * scale);
            CHECK(frame.rows == 12 * scale);
        }
        CHECK_FALSE(capture.read(frame));
    }
}

TEST_CASE("Every active sensor and action has a distinct display name", "[Presentation][Analysis]")
{
    std::set<std::string> sensors;
    for (unsigned index = 0; index < Sensor::NUM_SENSES; ++index) {
        const auto name = sensorName(static_cast<Sensor>(index));
        CAPTURE(index, name);
        CHECK_FALSE(name.empty());
        CHECK(sensors.insert(name).second);
    }

    std::set<std::string> actions;
    for (unsigned index = 0; index < Action::NUM_ACTIONS; ++index) {
        const auto name = actionName(static_cast<Action>(index));
        CAPTURE(index, name);
        CHECK_FALSE(name.empty());
        CHECK(actions.insert(name).second);
    }
}

TEST_CASE_METHOD(PresentationFixture, "Genome output wraps after eight hexadecimal genes",
                 "[Presentation][SimulationPresentation]")
{
    auto genome = std::make_shared<Genome>();
    for (unsigned index = 0; index < 9; ++index) {
        genome->add(people[1].genome->geneAt(0));
    }
    people[1].genome = genome;

    std::string output;
    {
        ConsoleCapture capture;
        presentation.displaySampleGenomes(people, params.startup.population, 1);
        output = capture.text();
    }
    const std::string marker = "Individual ID 1\n";
    const auto start = output.find(marker);
    REQUIRE(start != std::string::npos);

    std::istringstream sample(output.substr(start + marker.size()));
    std::string line;
    REQUIRE(static_cast<bool>(std::getline(sample, line)));
    CHECK(line.size() == 71);
    CHECK(line.find_first_not_of("0123456789abcdef ") == std::string::npos);
    REQUIRE(static_cast<bool>(std::getline(sample, line)));
    CHECK(line.size() == 8);
    CHECK(line.find_first_not_of("0123456789abcdef") == std::string::npos);
}

TEST_CASE_METHOD(PresentationFixture, "Signal summaries report spread and mean intensity for the grid",
                 "[Presentation][Analysis]")
{
    Signals signals(grid);
    signals.init(1);
    std::string output;
    {
        ConsoleCapture capture;
        displaySignalUse(signals, grid);
        signals.increment(0, {0, 0});
        displaySignalUse(signals, grid);
        output = capture.text();
    }

    std::istringstream lines(output);
    std::string line;
    REQUIRE(static_cast<bool>(std::getline(lines, line)));
    CHECK(line == "Signal spread 0%, average 0");
    REQUIRE(static_cast<bool>(std::getline(lines, line)));
    std::istringstream summary(line);
    std::string signalLabel, spreadLabel, meanLabel;
    std::string separator;
    double spread, mean;
    REQUIRE(static_cast<bool>(summary >> signalLabel >> spreadLabel >> spread >> separator >> meanLabel >> mean));
    CHECK(signalLabel == "Signal");
    CHECK(spreadLabel == "spread");
    CHECK(separator == "%,");
    CHECK(meanLabel == "average");
    CHECK(spread == Catch::Approx(4.0 / (grid.sizeX() * grid.sizeY())).epsilon(0.00001));
    CHECK(mean == Catch::Approx(6.0 / (grid.sizeX() * grid.sizeY())));
}

TEST_CASE_METHOD(PresentationFixture, "Starting a new presentation world discards the previous pending video",
                 "[Presentation][SimulationPresentation][ImageWriter]")
{
    presentation.startWorld(grid, people);
    presentation.saveVideoFrame(0, 5, params.displayScale, params.agentSize);

    presentation.startWorld(grid, people);
    presentation.saveGenerationVideo(5, params.imageDir);

    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000005.avi"));
}

TEST_CASE_METHOD(PresentationFixture, "ImageWriter counts asynchronous requests rejected before the worker starts",
                 "[Presentation][ImageWriter]")
{
    ImageWriter writer(grid, people);

    CHECK(writer.droppedFrameCount.load() == 0);
    CHECK_FALSE(writer.saveVideoFrame(params.displayScale, params.agentSize));
    CHECK_FALSE(writer.saveVideoFrame(params.displayScale, params.agentSize));
    CHECK(writer.droppedFrameCount.load() == 2);
}

} // namespace
} // namespace BS
