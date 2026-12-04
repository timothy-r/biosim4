#include "analysis.h"
#include "imageWriter.h"
#include "paramManager.h"
#include "simulationPresentation.h"
#include "support/temporaryDirectory.h"

#include "../../common/include/grid.h"
#include "../../common/include/random.h"
#include "../../domain/include/people.h"
#include "../../domain/include/signals.h"

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>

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
        params.sizeX = 8;
        params.sizeY = 6;
        params.population = 3;
        params.logDir = directory.path().string();
        params.imageDir = params.logDir;
        grid.init(params.signalLayers, params.sizeX, params.sizeY);
        people.init(params.population);

        auto genome = std::make_shared<Genome>();
        genome->add(Gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192});
        for (uint16_t index = 1; index <= params.population; ++index) {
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
        presentation.displaySampleGenomes(people, params.population, 1);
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
    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    presentation.appendEpochLog(0, 3, 0, people, params, generator);
    presentation.appendEpochLog(1, 2, 1, people, params, generator);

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
    params.population = 2;
    params.genomeComparisonMethod = GenomeComparisonMethod::JaroWinkler;
    people.init(params.population);
    const Gene gene{SENSOR, LOC_X, ACTION, MOVE_Y, 8192};
    people[1].genome = std::make_shared<Genome>();
    people[1].genome->add(gene);
    people[2].genome = std::make_shared<Genome>();
    people[2].genome->add(gene);
    people[2].genome->add(gene);

    RandomUintGenerator generator;
    generator.initialize(true, 12345);
    presentation.appendEpochLog(0, 2, 0, people, params, generator);

    std::ifstream report(directory.path() / "epoch-log.txt");
    unsigned generation, survivors, murders;
    double diversity, averageLength;
    REQUIRE(static_cast<bool>(report >> generation >> survivors >> diversity >> averageLength >> murders));
    CHECK(generation == 0);
    CHECK(survivors == 2);
    CHECK(averageLength == Catch::Approx(1.53));
    CHECK(murders == 0);
}

TEST_CASE_METHOD(PresentationFixture, "ImageWriter skips empty generations and discards reset frames",
                 "[Presentation][ImageWriter]")
{
    ImageWriter writer(grid, people, params);
    writer.saveGenerationVideo(3);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000003.avi"));

    REQUIRE(writer.saveVideoFrameSync(0, 4));
    writer.startNewGeneration();
    writer.saveGenerationVideo(4);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000004.avi"));
}

TEST_CASE_METHOD(PresentationFixture, "SimulationPresentation writes a generation video and clears its frames",
                 "[Presentation][SimulationPresentation][ImageWriter][Video]")
{
    // Configuration can differ from the size of the grid being rendered.
    params.sizeX = 4;
    params.sizeY = 4;
    presentation.startWorld(grid, people, params);
    presentation.saveVideoFrame(0, 7);
    presentation.saveVideoFrame(1, 7);
    presentation.saveGenerationVideo(7);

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

    presentation.saveGenerationVideo(8);
    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000008.avi"));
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
        presentation.displaySampleGenomes(people, params.population, 1);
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
    presentation.startWorld(grid, people, params);
    presentation.saveVideoFrame(0, 5);

    presentation.startWorld(grid, people, params);
    presentation.saveGenerationVideo(5);

    CHECK_FALSE(std::filesystem::exists(directory.path() / "gen-000005.avi"));
}

TEST_CASE_METHOD(PresentationFixture, "ImageWriter counts asynchronous requests rejected before the worker starts",
                 "[Presentation][ImageWriter]")
{
    ImageWriter writer(grid, people, params);

    CHECK(writer.droppedFrameCount.load() == 0);
    CHECK_FALSE(writer.saveVideoFrame(0, 0));
    CHECK_FALSE(writer.saveVideoFrame(1, 0));
    CHECK(writer.droppedFrameCount.load() == 2);
}

} // namespace
} // namespace BS
