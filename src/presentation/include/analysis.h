#pragma once

#include <string>

#include "../../domain/include/action.h"
#include "../../domain/include/sensor.h"

namespace BS {

class Grid;
class People;
class Signals;
struct EpochLogEntry;

std::string sensorName(Sensor sensor);
std::string actionName(Action action);
void printSensorsActions();
void displaySampleGenomes(const People &people, unsigned populationSize, unsigned count);
void displaySignalUse(const Signals &signals, const Grid &grid);
bool appendEpochLog(const EpochLogEntry &entry, const std::string &logDir);

} // namespace BS
