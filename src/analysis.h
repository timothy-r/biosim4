#pragma once

#include <string>

#include "domain/include/action.h"
#include "domain/include/sensor.h"

namespace BS {

std::string sensorName(Sensor sensor);
std::string actionName(Action action);
void printSensorsActions();
void displaySampleGenomes(unsigned count);
void appendEpochLog(unsigned generation, unsigned numberSurvivors, unsigned murderCount);

} // namespace BS
