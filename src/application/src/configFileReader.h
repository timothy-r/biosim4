#pragma once

#include <optional>
#include <string>
#include <vector>

namespace BS {

struct ConfigEntry {
    std::string name;
    std::string value;
};

// Returns assignments in file order, or nullopt if the file could not be opened.
std::optional<std::vector<ConfigEntry>> readConfigFile(const std::string &filename);

} // namespace BS
