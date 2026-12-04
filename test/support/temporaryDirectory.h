#pragma once

#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>

namespace BS::Test {

class TemporaryDirectory {
public:
    explicit TemporaryDirectory(const std::string &prefix)
    {
        const auto root = std::filesystem::temp_directory_path();
        std::random_device random;
        for (unsigned attempt = 0; attempt < 16; ++attempt) {
            auto candidate = root / (prefix + std::to_string(random()));
            if (std::filesystem::create_directory(candidate)) {
                directory.swap(candidate);
                return;
            }
        }
        throw std::runtime_error("Could not create a unique temporary directory for " + prefix);
    }

    ~TemporaryDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(directory, error);
    }

    TemporaryDirectory(const TemporaryDirectory &) = delete;
    TemporaryDirectory &operator=(const TemporaryDirectory &) = delete;

    const std::filesystem::path &path() const { return directory; }

private:
    std::filesystem::path directory;
};

} // namespace BS::Test
