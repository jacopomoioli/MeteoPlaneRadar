#pragma once
#include <PNGdec.h>

// CHMU, RainViewer, and storm watch open, decode, and close PNGs on the same
// serialized feed worker. The decoder and its row callbacks belong to that task.
extern PNG radarPng;
