// imageWriter.cpp

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <iomanip>
#include <mutex>
#include <condition_variable>
#include "../include/imageWriter.h"
#include "../../common/include/grid.h"
#include "../../domain/include/people.h"
#define cimg_use_opencv 1
#define cimg_display 0
#include "CImg.h"
#include <opencv2/imgcodecs.hpp>

namespace BS {

static cimg_library::CImg<uint8_t> renderFrame(const ImageFrameData &data)
{
    using namespace cimg_library;

    const auto scale = data.displayScale;
    const auto sizeY = data.height;

    CImg<uint8_t> image(data.width * scale, sizeY * scale,
                        1,   // Z depth
                        3,   // color channels
                        255);  // initial value
    uint8_t color[3];

    // Draw barrier locations

    color[0] = color[1] = color[2] = 0x88;
    for (Coord loc : data.barrierLocs) {
            image.draw_rectangle(
                loc.x       * scale - (scale / 2), ((sizeY - loc.y) - 1)   * scale - (scale / 2),
                (loc.x + 1) * scale, ((sizeY - (loc.y - 0))) * scale,
                color,  // rgb
                1.0);  // alpha
    }

    // Draw agents

    constexpr uint8_t maxColorVal = 0xb0;
    constexpr uint8_t maxLumaVal = 0xb0;

    auto rgbToLuma = [](uint8_t r, uint8_t g, uint8_t b) { return (r+r+r+b+g+g+g+g) / 8; };

    for (size_t i = 0; i < data.indivLocs.size(); ++i) {
        int c = data.indivColors[i];
            color[0] = (c);                  // R: 0..255
            color[1] = ((c & 0x1f) << 3);    // G: 0..255
            color[2] = ((c & 7)    << 5);    // B: 0..255

            // Prevent color mappings to very bright colors (hard to see):
            if (rgbToLuma(color[0], color[1], color[2]) > maxLumaVal) {
                if (color[0] > maxColorVal) color[0] %= maxColorVal;
                if (color[1] > maxColorVal) color[1] %= maxColorVal;
                if (color[2] > maxColorVal) color[2] %= maxColorVal;
            }

        image.draw_circle(
                data.indivLocs[i].x * scale,
                ((sizeY - data.indivLocs[i].y) - 1) * scale,
                data.agentSize,
                color,  // rgb
                1.0);  // alpha
    }

    return image;
}

void ImageWriter::saveOneFrameImmed(const ImageFrameData &data)
{
    imageList->push_back(renderFrame(data));
}


ImageWriter::ImageWriter(const Grid &grid, const People &people)
    : droppedFrameCount{0}, grid{grid}, people{people},
      imageList{std::make_unique<cimg_library::CImgList<uint8_t>>()},
      busy{true}, dataReady{false}, abortRequested{false}
{
    startNewGeneration();
}


ImageWriter::~ImageWriter() noexcept = default;


void ImageWriter::startNewGeneration()
{
    imageList->clear();
    skippedFrames = 0;
}




// Submit a frame to the worker. The simulation is the sole producer.
bool ImageWriter::saveVideoFrame(unsigned displayScale, unsigned agentSize)
{
    if (busy) {
        ++droppedFrameCount;
        return false;
    }

    busy = true;
    captureFrame(data, displayScale, agentSize);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        dataReady = true;
    }
    condVar.notify_one();
    return true;
}


bool ImageWriter::saveVideoFrameSync(unsigned displayScale, unsigned agentSize)
{
    captureFrame(data, displayScale, agentSize);
    saveOneFrameImmed(data);
    return true;
}


void ImageWriter::saveLiveFrame(const std::filesystem::path &directory, unsigned displayScale, unsigned agentSize)
{
    ImageFrameData frame;
    captureFrame(frame, displayScale, agentSize);
    auto image = renderFrame(frame);

    // CImg stores separate RGB planes. OpenCV expects an interleaved BGR image.
    const cv::Size size(image.width(), image.height());
    const std::vector<cv::Mat> channels{
        cv::Mat(size, CV_8UC1, image.data(0, 0, 0, 2)),
        cv::Mat(size, CV_8UC1, image.data(0, 0, 0, 1)),
        cv::Mat(size, CV_8UC1, image.data(0, 0, 0, 0)),
    };
    cv::Mat pixels;
    cv::merge(channels, pixels);

    const auto temporary = directory / "latest.tmp.jpg";
    if (!cv::imwrite(temporary.string(), pixels)) {
        throw std::runtime_error("Could not encode a live frame in " + directory.string());
    }
    // Rename in the same directory so readers only see complete JPEGs.
    std::filesystem::rename(temporary, directory / "latest.jpg");
}

void ImageWriter::captureFrame(ImageFrameData &frame, unsigned displayScale, unsigned agentSize) const
{
    frame.width = grid.sizeX();
    frame.height = grid.sizeY();
    frame.displayScale = displayScale;
    frame.agentSize = agentSize;
    frame.indivLocs.clear();
    frame.indivColors.clear();

    const auto population = people.populationSize();
    for (unsigned index = 1; index <= population; ++index) {
        const Individual &individual = people[index];
        if (individual.alive) {
            frame.indivLocs.push_back(individual.loc);
            frame.indivColors.push_back(individual.genome->color());
        }
    }

    const auto &barriers = grid.getBarrierLocations();
    frame.barrierLocs.assign(barriers.begin(), barriers.end());
}


// ToDo: put save_video() in its own thread
void ImageWriter::saveGenerationVideo(unsigned generation, const std::string &imageDir)
{
    if (imageList->size() > 0) {
        std::stringstream videoFilename;
        videoFilename << imageDir << "/gen-"
                      << std::setfill('0') << std::setw(6) << generation
                      << ".avi";
        cv::setNumThreads(2);
        imageList->save_video(videoFilename.str().c_str(),
                             25,
                             "H264");
        if (skippedFrames > 0) {
            std::cout << "Video skipped " << skippedFrames << " frames" << std::endl;
        }
    }
    startNewGeneration();
}


void ImageWriter::abort()
{
    {
        std::lock_guard<std::mutex> lck(mutex_);
        busy = true;
        abortRequested = true;
        dataReady = true;
    }
    condVar.notify_one();
}


// Renders a captured frame before allowing the producer to reuse its storage.
void ImageWriter::saveFrameThread()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        busy = abortRequested;
    }
    std::cout << "Imagewriter thread started." << std::endl;

    while (true) {
        // wait for job on queue
        std::unique_lock<std::mutex> lck(mutex_);
        condVar.wait(lck, [&]{ return dataReady; });
        dataReady = false;

        if (abortRequested) {
            break;
        }

        saveOneFrameImmed(data);
        busy = false;
    }
    std::cout << "Image writer thread exiting." << std::endl;
}

} // end namespace BS
