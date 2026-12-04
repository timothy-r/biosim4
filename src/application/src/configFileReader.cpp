#include "configFileReader.h"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace BS {

std::optional<std::vector<ConfigEntry>> readConfigFile(const std::string &filename)
{
    std::ifstream file(filename);
    if (!file.is_open()) {
        return std::nullopt;
    }

    std::vector<ConfigEntry> entries;
    std::string line;
    while (std::getline(file, line)) {
        line.erase(std::remove_if(line.begin(), line.end(),
                                  [](unsigned char c) { return std::isspace(c); }),
                   line.end());
        if (line.empty() || line.front() == '#') {
            continue;
        }

        const auto delimiter = line.find('=');
        if (delimiter == std::string::npos) {
            continue;
        }

        const auto valueStart = delimiter + 1;
        const auto comment = line.find('#', valueStart);
        const auto valueEnd = comment == std::string::npos ? line.size() : comment;
        if (valueStart == valueEnd) {
            continue;
        }
        entries.push_back({line.substr(0, delimiter), line.substr(valueStart, valueEnd - valueStart)});
    }
    return entries;
}

} // namespace BS
