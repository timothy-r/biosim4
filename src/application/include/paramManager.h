#pragma once

#include <functional>
#include <map>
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
    // Returns whether a setting scheduled for this generation changed after validation.
    bool reloadFromConfigFile(unsigned generationNumber, const People &people);

private:
    using SettingChanged = std::function<bool(const Params &, const Params &)>;
    using ScheduledSettings = std::map<std::string, SettingChanged>;

    ScheduledSettings applyConfigFile(unsigned generationNumber);
    SettingChanged ingestParameter(const std::string &name, const std::string &value);

    Params privParams;
    std::string configFilename;
};

} // namespace BS
