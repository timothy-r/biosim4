#include "../include/paramManager.h"
#include "configFileReader.h"
#include "../../common/include/grid.h"
#include "../../domain/include/challenge.h"
#include "../../domain/include/people.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

// To add a parameter, update Params, setDefaults(), ingestParameter(), and biosim4.ini.

namespace BS {

const Params &ParamManager::getParamRef() const
{
    return privParams;
}

void ParamManager::setDefaults()
{
    privParams.startup.sizeX = 128;
    privParams.startup.sizeY = 128;
    privParams.startup.genomeInitialLengthMin = 24;
    privParams.startup.genomeInitialLengthMax = 24;
    privParams.startup.genomeMaxLength = 300;
    privParams.startup.population = 3000;
    privParams.startup.numThreads = 4;
    privParams.startup.deterministic = false;
    privParams.startup.RNGSeed = 12345678;
    privParams.startup.signalLayers = 1;

    privParams.challenge = 6;
    privParams.altruism = {};

    privParams.logDir = "./logs/";
    privParams.imageDir = "./images/";
    privParams.stepsPerGeneration = 300;
    privParams.maxGenerations = 200000;
    privParams.barrierType = 0;
    privParams.maxNumberNeurons = 5;
    privParams.pointMutationRate = 0.001;
    privParams.geneInsertionDeletionRate = 0.0;
    privParams.deletionRatio = 0.5;
    privParams.killEnable = false;
    privParams.sexualReproduction = true;
    privParams.chooseParentsByFitness = true;
    privParams.populationSensorRadius = 2.5;
    privParams.signalSensorRadius = 2.0;
    privParams.responsivenessCurveKFactor = 2;
    privParams.longProbeDistance = 16;
    privParams.shortProbeBarrierDistance = 4;
    privParams.saveVideo = true;
    privParams.videoStride = 25;
    privParams.videoSaveFirstFrames = 2;
    privParams.displayScale = 8;
    privParams.agentSize = 4;
    privParams.genomeAnalysisStride = privParams.videoStride;
    privParams.displaySampleGenomes = 5;
    privParams.genomeComparisonMethod = GenomeComparisonMethod::HammingBits;
    privParams.updateGraphLog = true;
    privParams.updateGraphLogStride = privParams.videoStride;
    privParams.graphLogUpdateCommand = "/usr/bin/gnuplot --persist ./tools/graphlog.gp";
}


void ParamManager::registerConfigFile(const char *filename)
{
    configFilename = std::string(filename);
}


static bool readUnsigned(const std::string &text, unsigned &value)
{
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}


bool checkIfInt(const std::string &s)
{
    //return s.find_first_not_of("-0123456789") == std::string::npos;
    std::istringstream iss(s);
    int i;
    iss >> std::noskipws >> i; // noskipws considers leading whitespace invalid
    // Check the entire string was consumed and if either failbit or badbit is set
    return iss.eof() && !iss.fail();
}


static bool readFloat(const std::string &text, double &value)
{
    std::istringstream input(text);
    input >> std::noskipws >> value;
    return input.eof() && !input.fail();
}


bool checkIfBool(const std::string &s)
{
    return s == "0" || s == "1" || s == "true" || s == "false";
}


bool getBoolVal(const std::string &s)
{
    if (s == "true" || s == "1")
        return true;
    else if (s == "false" || s == "0")
        return false;
    else
        return false;
}


ParamManager::SettingChanged ParamManager::ingestParameter(const std::string &name, const std::string &val)
{
    unsigned uVal = 0;
    const bool isUint = readUnsigned(val, uVal);
    double dVal = 0.0;
    const bool isFloat = readFloat(val, dVal);
    const bool isBool = checkIfBool(val);
    const bool bVal = getBoolVal(val);

    const auto apply = [this](auto field, const auto &value) -> SettingChanged {
        privParams.*field = value;
        return [field](const Params &before, const Params &after) {
            return before.*field != after.*field;
        };
    };

    const auto applyStartup = [this](auto field, const auto &value) -> SettingChanged {
        privParams.startup.*field = value;
        return [field](const Params &before, const Params &after) {
            return before.startup.*field != after.startup.*field;
        };
    };

    const auto applyAltruism = [this](auto field, const auto &value) -> SettingChanged {
        privParams.altruism.*field = value;
        return [field](const Params &before, const Params &after) {
            return before.altruism.*field != after.altruism.*field;
        };
    };

    if (name == "sizex" && isUint && uVal >= 2 && uVal <= (uint16_t)-1) {
        return applyStartup(&StartupSettings::sizeX, uVal);
    }
    if (name == "sizey" && isUint && uVal >= 2 && uVal <= (uint16_t)-1) {
        return applyStartup(&StartupSettings::sizeY, uVal);
    }
    if (name == "challenge" && isUint && uVal < (uint16_t)-1) {
        return apply(&Params::challenge, uVal);
    }
    if (name == "altruismfirstkingeneration" && isUint && uVal > 0) {
        return applyAltruism(&AltruismSettings::firstKinGeneration, uVal);
    }
    if (name == "altruismsimilaritythreshold" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
        return applyAltruism(&AltruismSettings::similarityThreshold, dVal);
    }
    // Keep the number of parent pool entries representable by the unsigned genome sampler.
    if (name == "altruismpassespersacrifice" && isUint && uVal > 0
        && uVal <= std::numeric_limits<uint16_t>::max()) {
        return applyAltruism(&AltruismSettings::passesPerSacrifice, uVal);
    }
    if (name == "genomeinitiallengthmin" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return applyStartup(&StartupSettings::genomeInitialLengthMin, uVal);
    }
    if (name == "genomeinitiallengthmax" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return applyStartup(&StartupSettings::genomeInitialLengthMax, uVal);
    }
    if (name == "logdir") {
        return apply(&Params::logDir, val);
    }
    if (name == "imagedir") {
        return apply(&Params::imageDir, val);
    }
    if (name == "population" && isUint && uVal > 0 && uVal < (uint32_t)-1) {
        return applyStartup(&StartupSettings::population, uVal);
    }
    if (name == "stepspergeneration" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return apply(&Params::stepsPerGeneration, uVal);
    }
    if (name == "maxgenerations" && isUint && uVal > 0 && uVal < 0x7fffffff) {
        return apply(&Params::maxGenerations, uVal);
    }
    if (name == "barriertype" && isUint && uVal < (uint32_t)-1) {
        return apply(&Params::barrierType, uVal);
    }
    if (name == "numthreads" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return applyStartup(&StartupSettings::numThreads, uVal);
    }
    if (name == "signallayers" && isUint && uVal < (uint16_t)-1) {
        return applyStartup(&StartupSettings::signalLayers, uVal);
    }
    if (name == "genomemaxlength" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return applyStartup(&StartupSettings::genomeMaxLength, uVal);
    }
    if (name == "maxnumberneurons" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
        return apply(&Params::maxNumberNeurons, uVal);
    }
    if (name == "pointmutationrate" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
        return apply(&Params::pointMutationRate, dVal);
    }
    if (name == "geneinsertiondeletionrate" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
        return apply(&Params::geneInsertionDeletionRate, dVal);
    }
    if (name == "deletionratio" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
        return apply(&Params::deletionRatio, dVal);
    }
    if (name == "killenable" && isBool) {
        return apply(&Params::killEnable, bVal);
    }
    if (name == "sexualreproduction" && isBool) {
        return apply(&Params::sexualReproduction, bVal);
    }
    if (name == "chooseparentsbyfitness" && isBool) {
        return apply(&Params::chooseParentsByFitness, bVal);
    }
    if (name == "populationsensorradius" && isFloat && dVal > 0.0) {
        return apply(&Params::populationSensorRadius, dVal);
    }
    if (name == "signalsensorradius" && isFloat && dVal > 0.0) {
        return apply(&Params::signalSensorRadius, dVal);
    }
    if (name == "responsivenesscurvekfactor" && isUint && uVal >= 1 && uVal <= 20) {
        return apply(&Params::responsivenessCurveKFactor, uVal);
    }
    if (name == "longprobedistance" && isUint && uVal > 0) {
        return apply(&Params::longProbeDistance, uVal);
    }
    if (name == "shortprobebarrierdistance" && isUint && uVal > 0) {
        return apply(&Params::shortProbeBarrierDistance, uVal);
    }
    if (name == "savevideo" && isBool) {
        return apply(&Params::saveVideo, bVal);
    }
    if (name == "videostride" && isUint && uVal > 0) {
        return apply(&Params::videoStride, uVal);
    }
    if (name == "videosavefirstframes" && isUint) {
        return apply(&Params::videoSaveFirstFrames, uVal);
    }
    if (name == "displayscale" && isUint && uVal > 0) {
        return apply(&Params::displayScale, uVal);
    }
    if (name == "agentsize" && isFloat && dVal > 0.0) {
        return apply(&Params::agentSize, dVal);
    }
    if (name == "genomeanalysisstride" && isUint && uVal > 0) {
        return apply(&Params::genomeAnalysisStride, uVal);
    }
    if (name == "genomeanalysisstride" && val == "videoStride") {
        return apply(&Params::genomeAnalysisStride, privParams.videoStride);
    }
    if (name == "displaysamplegenomes" && isUint) {
        return apply(&Params::displaySampleGenomes, uVal);
    }
    if (name == "genomecomparisonmethod" && isUint) {
        return apply(&Params::genomeComparisonMethod, static_cast<GenomeComparisonMethod>(uVal));
    }
    if (name == "updategraphlog" && isBool) {
        return apply(&Params::updateGraphLog, bVal);
    }
    if (name == "updategraphlogstride" && isUint && uVal > 0) {
        return apply(&Params::updateGraphLogStride, uVal);
    }
    if (name == "updategraphlogstride" && val == "videoStride") {
        return apply(&Params::updateGraphLogStride, privParams.videoStride);
    }
    if (name == "deterministic" && isBool) {
        return applyStartup(&StartupSettings::deterministic, bVal);
    }
    if (name == "rngseed" && isUint) {
        return applyStartup(&StartupSettings::RNGSeed, uVal);
    }
    // Accept legacy settings whose values are no longer consumed by the simulator.
    if ((name == "responsiveness" || name == "valencesaturationmag") && isFloat && dVal >= 0.0) {
        return {};
    }
    std::cout << "Invalid param: " << name << " = " << val << std::endl;
    return {};
}


void ParamManager::updateFromConfigFile(unsigned generationNumber)
{
    applyConfigFile(generationNumber);
}

ParamManager::ScheduledSettings ParamManager::applyConfigFile(unsigned generationNumber)
{
    ScheduledSettings scheduledSettings;
    auto entries = readConfigFile(configFilename);
    if (!entries) {
        std::cerr << "Couldn't open config file " << configFilename << ".\n" << std::endl;
        return scheduledSettings;
    }

    for (auto &[name, value] : *entries) {
        // Process the generation specifier if present:
        bool scheduledNow = false;
        const auto generationDelimiterPos = name.find('@');
        if (generationDelimiterPos != std::string::npos) {
            const auto generationSpecifier = name.substr(generationDelimiterPos + 1);
            unsigned activeFromGeneration = 0;
            if (!readUnsigned(generationSpecifier, activeFromGeneration)) {
                std::cerr << "Invalid generation specifier: " << name << ".\n";
                continue;
            }
            if (activeFromGeneration > generationNumber) {
                continue; // This parameter value is not active yet
            }
            scheduledNow = activeFromGeneration == generationNumber;
            name.resize(generationDelimiterPos);
        }

        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        if (auto changed = ingestParameter(name, value)) {
            if (scheduledNow) {
                scheduledSettings.insert_or_assign(name, std::move(changed));
            } else {
                scheduledSettings.erase(name);
            }
        }
    }
    return scheduledSettings;
}


namespace {

bool usesHamming(GenomeComparisonMethod method)
{
    return method == GenomeComparisonMethod::HammingBits || method == GenomeComparisonMethod::HammingBytes;
}

const char *genomeConfigurationError(const Params &params)
{
    if (params.genomeComparisonMethod != GenomeComparisonMethod::JaroWinkler
        && !usesHamming(params.genomeComparisonMethod)) {
        return "genomeComparisonMethod must be 0 (Jaro-Winkler), 1 (Hamming Bits), or 2 (Hamming Bytes).";
    }
    if (params.startup.genomeInitialLengthMin > params.startup.genomeInitialLengthMax) {
        return "genomeInitialLengthMin must not exceed genomeInitialLengthMax.";
    }
    if (params.startup.genomeInitialLengthMax > params.startup.genomeMaxLength) {
        return "genomeInitialLengthMax must not exceed genomeMaxLength.";
    }
    if (usesHamming(params.genomeComparisonMethod)
        && (params.startup.genomeInitialLengthMin != params.startup.genomeInitialLengthMax
            || params.geneInsertionDeletionRate != 0.0)) {
        return "Hamming genome comparison requires fixed-length genomes. "
               "Use genomeComparisonMethod = 0 (Jaro-Winkler) for variable lengths.";
    }
    return nullptr;
}

bool hasUniformGenomeLength(const People &people, unsigned population)
{
    const auto length = people[1].genome->size();
    for (unsigned index = 2; index <= population; ++index) {
        if (people[index].genome->size() != length) {
            return false;
        }
    }
    return true;
}

} // namespace

void ParamManager::checkParameters() const
{
    if (!Challenge::supports(privParams.challenge)) {
        throw std::invalid_argument("Unsupported challenge " + std::to_string(privParams.challenge) + ".");
    }
    if (privParams.startup.signalLayers == 0) {
        throw std::invalid_argument("signalLayers must be at least 1 because the simulator uses layer 0.");
    }
    if (privParams.startup.population >= Grid::BARRIER) {
        throw std::invalid_argument("Population exceeds the number of agent IDs the grid can represent.");
    }
    if (const auto *error = genomeConfigurationError(privParams)) {
        throw std::invalid_argument(error);
    }
    if (privParams.startup.deterministic && privParams.startup.numThreads != 1) {
        std::cerr << "Warning: When deterministic is true, you probably want to set numThreads = 1." << std::endl;
    }
}

bool ParamManager::reloadFromConfigFile(unsigned generationNumber, const People &people)
{
    auto previous = privParams;
    const auto scheduledSettings = applyConfigFile(generationNumber);

    if (!(privParams.startup == previous.startup)) {
        privParams.startup = previous.startup;
        std::cerr << "Ignoring changes to startup-only settings.\n";
    }

    if (!Challenge::supports(privParams.challenge)) {
        std::cerr << "Ignoring unsupported challenge " << privParams.challenge
                  << "; continuing with challenge " << previous.challenge << ".\n";
        privParams.challenge = previous.challenge;
    }

    const char *error = genomeConfigurationError(privParams);
    if (!error && usesHamming(privParams.genomeComparisonMethod) && !usesHamming(previous.genomeComparisonMethod)
        && !hasUniformGenomeLength(people, privParams.startup.population)) {
        error = "Cannot switch to Hamming genome comparison while the population has mixed genome lengths.";
    }
    if (error) {
        privParams.genomeComparisonMethod = previous.genomeComparisonMethod;
        privParams.geneInsertionDeletionRate = previous.geneInsertionDeletionRate;
        std::cerr << "Ignoring incompatible genome settings: " << error << '\n';
    }

    return std::any_of(scheduledSettings.begin(), scheduledSettings.end(), [&](const auto &setting) {
        return setting.second(previous, privParams);
    });
}


} // end namespace BS
