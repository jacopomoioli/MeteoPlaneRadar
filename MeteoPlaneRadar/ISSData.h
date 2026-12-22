#pragma once
#include "ISSOrbit.h"
#include <stddef.h>
#include <stdint.h>

enum ISSPort {
  HARMONY_FORWARD, HARMONY_ZENITH, HARMONY_NADIR, UNITY_NADIR,
  ZVEZDA_AFT, POISK_ZENITH, RASSVET_NADIR, PRICHAL_NADIR, ISS_PORT_COUNT
};

enum ISSVehicle {
  ISS_EMPTY, ISS_DRAGON, ISS_SOYUZ, ISS_PROGRESS, ISS_CYGNUS,
  ISS_HTV, ISS_STARLINER, ISS_DREAM_CHASER, ISS_OTHER
};

static constexpr unsigned long ISS_POSITION_REFRESH_MS = 120000UL;

struct ISSDock {
  ISSVehicle vehicle;
  char name[40];
};

void ISSData_Tick();
uint32_t ISSData_Revision();
bool ISSData_Position(double utc, ISSPosition& position, bool backup);
bool ISSData_UsingBackup();
const char* ISSData_PositionStatus();
const ISSDock* ISSData_Docks();
const char* ISSData_DockingStatus();
