#include "../include/liveFramePublisher.h"
#include "../include/imageWriter.h"

#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <random>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace BS {
namespace {

std::string newRunId()
{
    std::random_device random;
    std::ostringstream id;
    id << std::hex << std::setfill('0');
    for (unsigned part = 0; part < 4; ++part) {
        id << std::setw(8) << static_cast<std::uint32_t>(random());
    }
    return id.str();
}

std::string utcTimestamp()
{
    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::floor<std::chrono::seconds>(now);
    const auto time = std::chrono::system_clock::to_time_t(seconds);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &time);
#else
    gmtime_r(&time, &utc);
#endif
    std::ostringstream timestamp;
    timestamp << std::put_time(&utc, "%Y-%m-%dT%H:%M:%S") << '.'
              << std::setfill('0') << std::setw(3)
              << std::chrono::duration_cast<std::chrono::milliseconds>(now - seconds).count() << 'Z';
    return timestamp.str();
}

constexpr std::uint64_t retainedFrames = 24;

} // namespace

LiveFramePublisher::LiveFramePublisher(std::filesystem::path directory) : directory{std::move(directory)}
{
    std::error_code error;
    std::filesystem::create_directories(this->directory, error);
    if (error) {
        throw std::invalid_argument("Could not create live frame directory: " + error.message());
    }
}

void LiveFramePublisher::start()
{
    try {
        runId = newRunId();
        frame.reset();
        generationStats.reset();
        altruismSettings.reset();
        nextFrame = {};
        writeStatus("running");
        enabled = true;

        // Remove only frame files owned by a previous publication in this directory.
        static const std::regex publishedFrame{R"(frame-[0-9a-f]{32}-[0-9]+(\.tmp)?\.jpg)"};
        for (const auto &file : std::filesystem::directory_iterator(directory)) {
            if (std::regex_match(file.path().filename().string(), publishedFrame)) {
                std::error_code error;
                std::filesystem::remove(file.path(), error);
            }
        }
    } catch (const std::exception &error) {
        disable(error.what());
    }
}

void LiveFramePublisher::publish(ImageWriter &writer, unsigned generation, unsigned step,
                                 unsigned displayScale, unsigned agentSize, bool force)
{
    const auto now = std::chrono::steady_clock::now();
    if (!enabled || (!force && now < nextFrame)) {
        return;
    }
    nextFrame = now + std::chrono::milliseconds(80);

    try {
        const auto sequence = frame ? frame->sequence + 1 : 1;
        const auto file = directory / frameName(sequence);
        writer.saveLiveFrame(file, displayScale, agentSize);

        // Keep the original latest.jpg endpoint available alongside versioned frames.
        const auto latestTemporary = directory / "latest.tmp.jpg";
        std::filesystem::copy_file(file, latestTemporary, std::filesystem::copy_options::overwrite_existing);
        std::filesystem::rename(latestTemporary, directory / "latest.jpg");

        frame = Frame{sequence, generation, step};
        writeStatus("running");
        if (sequence > retainedFrames) {
            std::error_code error;
            std::filesystem::remove(directory / frameName(sequence - retainedFrames), error);
        }
    } catch (const std::exception &error) {
        disable(error.what());
    }
}

void LiveFramePublisher::recordGeneration(const EpochLogEntry &entry)
{
    if (!enabled) {
        return;
    }
    generationStats = entry;
    try {
        writeStatus("running");
    } catch (const std::exception &error) {
        disable(error.what());
    }
}

void LiveFramePublisher::recordAltruismSettings(const AltruismSettingsStatus &settings)
{
    altruismSettings = settings;
}

void LiveFramePublisher::finish(bool stopped)
{
    if (!enabled) {
        return;
    }
    try {
        writeStatus(stopped ? "stopped" : "finished");
    } catch (const std::exception &error) {
        disable(error.what());
    }
}

std::string LiveFramePublisher::frameName(std::uint64_t sequence) const
{
    return "frame-" + runId + "-" + std::to_string(sequence) + ".jpg";
}

void LiveFramePublisher::writeStatus(const char *state) const
{
    const auto temporary = directory / "status.tmp.json";
    std::ofstream output;
    output.imbue(std::locale::classic());
    output.exceptions(std::ios::failbit | std::ios::badbit);
    output.open(temporary);
    output << "{\"runId\":\"" << runId << "\",\"state\":\""
           << state << "\",\"updatedAt\":\"" << utcTimestamp()
           << "\",\"frame\":";
    if (frame) {
        output << "{\"sequence\":" << frame->sequence << ",\"generation\":" << frame->generation
               << ",\"step\":" << frame->step << ",\"url\":\"/frames/" << frameName(frame->sequence) << "\"}";
    } else {
        output << "null";
    }
    output << ",\"generationStats\":";
    if (generationStats) {
        output << "{\"generation\":" << generationStats->generation
               << ",\"geneticDiversity\":" << generationStats->geneticDiversity
               << ",\"averageGenomeLength\":" << generationStats->averageGenomeLength << '}';
    } else {
        output << "null";
    }
    output << ",\"altruismSettings\":";
    if (altruismSettings) {
        const auto &settings = *altruismSettings;
        output << "{\"firstKinGeneration\":" << settings.values.firstKinGeneration
               << ",\"similarityThreshold\":" << settings.values.similarityThreshold
               << ",\"passesPerSacrifice\":" << settings.values.passesPerSacrifice
               << ",\"revision\":" << settings.revision
               << ",\"effectiveAt\":{\"generation\":" << settings.effectiveAt.generation
               << ",\"step\":" << settings.effectiveAt.step << "}}";
    } else {
        output << "null";
    }
    output << "}\n";
    output.close();
    std::filesystem::rename(temporary, directory / "status.json");
}

void LiveFramePublisher::disable(const char *error)
{
    std::cerr << "Live frame publishing stopped: " << error << '\n';
    enabled = false;
}

} // namespace BS
