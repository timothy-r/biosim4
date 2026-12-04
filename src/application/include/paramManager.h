#pragma once

#include <string>

#include "params.h"

namespace BS {

class People;

class ParamManager {
public:
    const Params &getParamRef() const;
    void setDefaults();
    void registerConfigFile(const char *filename);
    void updateFromConfigFile(unsigned generationNumber);
    void checkParameters() const;
    void reloadFromConfigFile(unsigned generationNumber, const People &people);

private:
    void ingestParameter(std::string name, std::string val);

    Params privParams;
    std::string configFilename;
};

} // namespace BS
