#pragma once

#include <string>

#include "params.h"

namespace BS {

class ParamManager {
public:
    const Params &getParamRef() const;
    void setDefaults();
    void registerConfigFile(const char *filename);
    void updateFromConfigFile(unsigned generationNumber);
    void checkParameters();

private:
    void ingestParameter(std::string name, std::string val);

    Params privParams;
    std::string configFilename;
};

} // namespace BS
