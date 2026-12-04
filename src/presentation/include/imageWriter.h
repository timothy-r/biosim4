#ifndef IMAGEWRITER_H_INCLUDED
#define IMAGEWRITER_H_INCLUDED

// Creates a graphic frame for each simStep, then
// assembles them into a video at the end of a generation.

#include <atomic>
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../../common/include/coord.h"

namespace cimg_library {
template<typename T> struct CImgList;
}

namespace BS {

class Grid;
class People;

// This holds all data needed to construct one image frame. The data is
// cached in this structure so that the image writer can work on it in
// a separate thread while the main thread starts a new simstep.
struct ImageFrameData {
    unsigned width;
    unsigned height;
    unsigned displayScale;
    unsigned agentSize;
    std::vector<Coord> indivLocs;
    std::vector<uint8_t> indivColors;
    std::vector<Coord> barrierLocs;
};


struct ImageWriter {
    ImageWriter(const Grid &grid, const People &people);
    ~ImageWriter() noexcept;
    void startNewGeneration();
    bool saveVideoFrame(unsigned displayScale, unsigned agentSize);
    bool saveVideoFrameSync(unsigned displayScale, unsigned agentSize);
    void saveLiveFrame(const std::filesystem::path &directory, unsigned displayScale, unsigned agentSize);
    void saveGenerationVideo(unsigned generation, const std::string &imageDir);
    void abort();
    void saveFrameThread(); // runs in a thread
    std::atomic<unsigned> droppedFrameCount;
private:
    void captureFrame(ImageFrameData &frame, unsigned displayScale, unsigned agentSize) const;
    void saveOneFrameImmed(const ImageFrameData &data);

    const Grid &grid;
    const People &people;
    std::unique_ptr<cimg_library::CImgList<uint8_t>> imageList;

    std::atomic<bool> busy;
    std::mutex mutex_;
    std::condition_variable condVar;
    bool dataReady;

    ImageFrameData data;
    bool abortRequested;
    unsigned skippedFrames;
};

} // end namespace BS

#endif // IMAGEWRITER_H_INCLUDED
