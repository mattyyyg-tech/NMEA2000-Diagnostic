#pragma once
#include <stdint.h>
// RGB values from android-companion MainActivity.java (alpha removed).
namespace AndroidPalette {
constexpr uint32_t background=0x080a0c, heading=0xffdf27, speed=0xffffff,
depth=0x6fd6ff, apparent=0x2f7fbf, trueWind=0x55e47d,
port=0xff4a52, starboard=0x55e47d, muted=0xaab8c5,
rim=0x53616e, settings=0x17232c, warning=0xffbb45,
shallow=0xff4545, depthBackground=0x050d16, cyan=0x00cfe8,
graphBackground=0x071722, graphGrid=0x285166, radarGrid=0x355a70,
simulationBanner=0x663000, bannerText=0xffdf80;
}
