#pragma once

#include <string>

#include "../../domain/include/action.h"
#include "../../domain/include/sensor.h"

namespace BS {

class Grid;
class People;
class Signals;
enum class GenomeComparisonMethod : unsigned;
struct RandomUintGenerator;

std::string sensorName(Sensor sensor);
std::string actionName(Action action);
void printSensorsActions();
void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count);
void displaySignalUse(const Signals &signals, const Grid &grid);
void appendEpochLog(unsigned generation, unsigned numberSurvivors, unsigned murderCount,
                    const People &people, const std::string &logDir,
                    GenomeComparisonMethod comparisonMethod, RandomUintGenerator &generator);

} // namespace BS
