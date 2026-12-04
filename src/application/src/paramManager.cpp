#include "../include/paramManager.h"
#include "../../common/include/grid.h"
#include "../../domain/include/people.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>

// To add a parameter, update Params, setDefaults(), ingestParameter(), and biosim4.ini.

namespace BS {

const Params &ParamManager::getParamRef() const
{
    return privParams;
}

void ParamManager::setDefaults()
{
    privParams.sizeX = 128;
    privParams.sizeY = 128;
    privParams.challenge = 6;

    privParams.genomeInitialLengthMin = 24;
    privParams.genomeInitialLengthMax = 24;
    privParams.genomeMaxLength = 300;
    privParams.logDir = "./logs/";
    privParams.imageDir = "./images/";
    privParams.population = 3000;
    privParams.stepsPerGeneration = 300;
    privParams.maxGenerations = 200000;
    privParams.barrierType = 0;
    privParams.numThreads = 4;
    privParams.signalLayers = 1;
    privParams.maxNumberNeurons = 5;
    privParams.pointMutationRate = 0.001;
    privParams.geneInsertionDeletionRate = 0.0;
    privParams.deletionRatio = 0.5;
    privParams.killEnable = false;
    privParams.sexualReproduction = true;
    privParams.chooseParentsByFitness = true;
    privParams.populationSensorRadius = 2.5;
    privParams.signalSensorRadius = 2.0;
    privParams.responsiveness = 0.5;
    privParams.responsivenessCurveKFactor = 2;
    privParams.longProbeDistance = 16;
    privParams.shortProbeBarrierDistance = 4;
    privParams.valenceSaturationMag = 0.5;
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
    privParams.deterministic = false;
    privParams.RNGSeed = 12345678;
    privParams.graphLogUpdateCommand = "/usr/bin/gnuplot --persist ./tools/graphlog.gp";
    privParams.parameterChangeGenerationNumber = 0;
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


void ParamManager::ingestParameter(std::string name, std::string val)
{
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c){ return std::tolower(c); });
    //std::cout << name << " " << val << '\n' << std::endl;

    unsigned uVal = 0;
    const bool isUint = readUnsigned(val, uVal);
    double dVal = 0.0;
    const bool isFloat = readFloat(val, dVal);
    bool isBool = checkIfBool(val);
    bool bVal = getBoolVal(val);

    do {
        if (name == "sizex" && isUint && uVal >= 2 && uVal <= (uint16_t)-1) {
            privParams.sizeX = uVal; break;
        }
        else if (name == "sizey" && isUint && uVal >= 2 && uVal <= (uint16_t)-1) {
            privParams.sizeY = uVal; break;
        }
        else if (name == "challenge" && isUint && uVal < (uint16_t)-1) {
            privParams.challenge = uVal; break;
        }
        else if (name == "genomeinitiallengthmin" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.genomeInitialLengthMin = uVal; break;
        }
        else if (name == "genomeinitiallengthmax" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.genomeInitialLengthMax = uVal; break;
        }
        else if (name == "logdir") {
            privParams.logDir = val; break;
        }
        else if (name == "imagedir") {
            privParams.imageDir = val; break;
        }
        else if (name == "population" && isUint && uVal > 0 && uVal < (uint32_t)-1) {
            privParams.population = uVal; break;
        }
        else if (name == "stepspergeneration" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.stepsPerGeneration = uVal; break;
        }
        else if (name == "maxgenerations" && isUint && uVal > 0 && uVal < 0x7fffffff) {
            privParams.maxGenerations = uVal; break;
        }
        else if (name == "barriertype" && isUint && uVal < (uint32_t)-1) {
            privParams.barrierType = uVal; break;
        }
        else if (name == "numthreads" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.numThreads = uVal; break;
        }
        else if (name == "signallayers" && isUint && uVal < (uint16_t)-1) {
            privParams.signalLayers = uVal; break;
        }
        else if (name == "genomemaxlength" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.genomeMaxLength = uVal; break;
        }
        else if (name == "maxnumberneurons" && isUint && uVal > 0 && uVal < (uint16_t)-1) {
            privParams.maxNumberNeurons = uVal; break;
        }
        else if (name == "pointmutationrate" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
            privParams.pointMutationRate = dVal; break;
        }
        else if (name == "geneinsertiondeletionrate" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
            privParams.geneInsertionDeletionRate = dVal; break;
        }
        else if (name == "deletionratio" && isFloat && dVal >= 0.0 && dVal <= 1.0) {
            privParams.deletionRatio = dVal; break;
        }
        else if (name == "killenable" && isBool) {
            privParams.killEnable = bVal; break;
        }
        else if (name == "sexualreproduction" && isBool) {
            privParams.sexualReproduction = bVal; break;
        }
        else if (name == "chooseparentsbyfitness" && isBool) {
            privParams.chooseParentsByFitness = bVal; break;
        }
        else if (name == "populationsensorradius" && isFloat && dVal > 0.0) {
            privParams.populationSensorRadius = dVal; break;
        }
        else if (name == "signalsensorradius" && isFloat && dVal > 0.0) {
            privParams.signalSensorRadius = dVal; break;
        }
        else if (name == "responsiveness" && isFloat && dVal >= 0.0) {
            privParams.responsiveness = dVal; break;
        }
        else if (name == "responsivenesscurvekfactor" && isUint && uVal >= 1 && uVal <= 20) {
            privParams.responsivenessCurveKFactor = uVal; break;
        }
        else if (name == "longprobedistance" && isUint && uVal > 0) {
            privParams.longProbeDistance = uVal; break;
        }
        else if (name == "shortprobebarrierdistance" && isUint && uVal > 0) {
            privParams.shortProbeBarrierDistance = uVal; break;
        }
        else if (name == "valencesaturationmag" && isFloat && dVal >= 0.0) {
            privParams.valenceSaturationMag = dVal; break;
        }
        else if (name == "savevideo" && isBool) {
            privParams.saveVideo = bVal; break;
        }
        else if (name == "videostride" && isUint && uVal > 0) {
            privParams.videoStride = uVal; break;
        }
        else if (name == "videosavefirstframes" && isUint) {
            privParams.videoSaveFirstFrames = uVal; break;
        }
        else if (name == "displayscale" && isUint && uVal > 0) {
            privParams.displayScale = uVal; break;
        }
        else if (name == "agentsize" && isFloat && dVal > 0.0) {
            privParams.agentSize = dVal; break;
        }
        else if (name == "genomeanalysisstride" && isUint && uVal > 0) {
            privParams.genomeAnalysisStride = uVal; break;
        }
        else if (name == "genomeanalysisstride" && val == "videoStride") {
            privParams.genomeAnalysisStride = privParams.videoStride; break;
        }
        else if (name == "displaysamplegenomes" && isUint) {
            privParams.displaySampleGenomes = uVal; break;
        }
        else if (name == "genomecomparisonmethod" && isUint) {
            privParams.genomeComparisonMethod = static_cast<GenomeComparisonMethod>(uVal); break;
        }
        else if (name == "updategraphlog" && isBool) {
            privParams.updateGraphLog = bVal; break;
        }
        else if (name == "updategraphlogstride" && isUint && uVal > 0) {
            privParams.updateGraphLogStride = uVal; break;
        }
        else if (name == "updategraphlogstride" && val == "videoStride") {
            privParams.updateGraphLogStride = privParams.videoStride; break;
        }
        else if (name == "deterministic" && isBool) {
            privParams.deterministic = bVal; break;
        }
        else if (name == "rngseed" && isUint) {
            privParams.RNGSeed = uVal; break;
        }
        else {
            std::cout << "Invalid param: " << name << " = " << val << std::endl;
        }
    } while (0);
}


void ParamManager::updateFromConfigFile(unsigned generationNumber)
{
    // std::ifstream is RAII, i.e. no need to call close
    std::ifstream cFile(configFilename.c_str());
    if (cFile.is_open()) {
        std::string line;
        while(getline(cFile, line)){
            line.erase(std::remove_if(line.begin(), line.end(),
                                      [](unsigned char c) { return std::isspace(c); }),
                       line.end());
            if (line.empty() || line.front() == '#') {
                continue;
            }
            const auto delimiterPos = line.find('=');
            if (delimiterPos == std::string::npos) {
                continue;
            }
            auto name = line.substr(0, delimiterPos);
            const auto valueWithComment = line.substr(delimiterPos + 1);
            const auto value = valueWithComment.substr(0, valueWithComment.find('#'));
            if (value.empty()) {
                continue;
            }

            // Process the generation specifier if present:
            auto generationDelimiterPos = name.find("@");
            if (generationDelimiterPos < name.size()) {
                const auto generationSpecifier = name.substr(generationDelimiterPos + 1);
                unsigned activeFromGeneration = 0;
                if (!readUnsigned(generationSpecifier, activeFromGeneration)) {
                    std::cerr << "Invalid generation specifier: " << name << ".\n";
                    continue;
                }
                if (activeFromGeneration > generationNumber) {
                    continue; // This parameter value is not active yet
                }
                else if (activeFromGeneration == generationNumber) {
                    // Parameter value became active at exactly this generation number
                    privParams.parameterChangeGenerationNumber = generationNumber;
                }
                name = name.substr(0, generationDelimiterPos);
            }

            ingestParameter(name, value);
        }
    }
    else {
        std::cerr << "Couldn't open config file " << configFilename << ".\n" << std::endl;
    }
}


namespace {

bool isSupportedChallenge(unsigned challenge)
{
    // The survival rules use IDs 0 through 18, plus 40 for unweighted center survival.
    return challenge <= 18 || challenge == 40;
}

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
    if (params.genomeInitialLengthMin > params.genomeInitialLengthMax) {
        return "genomeInitialLengthMin must not exceed genomeInitialLengthMax.";
    }
    if (params.genomeInitialLengthMax > params.genomeMaxLength) {
        return "genomeInitialLengthMax must not exceed genomeMaxLength.";
    }
    if (usesHamming(params.genomeComparisonMethod)
        && (params.genomeInitialLengthMin != params.genomeInitialLengthMax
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

auto startupSettings(Params &params)
{
    return std::tie(params.population, params.sizeX, params.sizeY, params.signalLayers,
                    params.numThreads, params.genomeInitialLengthMin, params.genomeInitialLengthMax,
                    params.genomeMaxLength);
}

} // namespace

void ParamManager::checkParameters() const
{
    if (!isSupportedChallenge(privParams.challenge)) {
        throw std::invalid_argument("Unsupported challenge " + std::to_string(privParams.challenge) + ".");
    }
    if (privParams.signalLayers == 0) {
        throw std::invalid_argument("signalLayers must be at least 1 because the simulator uses layer 0.");
    }
    if (privParams.population >= Grid::BARRIER) {
        throw std::invalid_argument("Population exceeds the number of agent IDs the grid can represent.");
    }
    if (const auto *error = genomeConfigurationError(privParams)) {
        throw std::invalid_argument(error);
    }
    if (privParams.deterministic && privParams.numThreads != 1) {
        std::cerr << "Warning: When deterministic is true, you probably want to set numThreads = 1." << std::endl;
    }
}

void ParamManager::reloadFromConfigFile(unsigned generationNumber, const People &people)
{
    auto previous = privParams;
    updateFromConfigFile(generationNumber);

    if (startupSettings(privParams) != startupSettings(previous)) {
        startupSettings(privParams) = startupSettings(previous);
        std::cerr << "Ignoring changes to startup-only world or genome settings.\n";
    }

    if (!isSupportedChallenge(privParams.challenge)) {
        std::cerr << "Ignoring unsupported challenge " << privParams.challenge
                  << "; continuing with challenge " << previous.challenge << ".\n";
        privParams.challenge = previous.challenge;
    }

    const char *error = genomeConfigurationError(privParams);
    if (!error && usesHamming(privParams.genomeComparisonMethod) && !usesHamming(previous.genomeComparisonMethod)
        && !hasUniformGenomeLength(people, privParams.population)) {
        error = "Cannot switch to Hamming genome comparison while the population has mixed genome lengths.";
    }
    if (error) {
        privParams.genomeComparisonMethod = previous.genomeComparisonMethod;
        privParams.geneInsertionDeletionRate = previous.geneInsertionDeletionRate;
        std::cerr << "Ignoring incompatible genome settings: " << error << '\n';
    }
}


} // end namespace BS
