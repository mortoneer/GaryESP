#ifndef GARY_H
#define GARY_H

// Gary: ESP32 helpers from Bikini Bottom. Include this to get everything that has no extra
// dependencies. Two modules are optional and must be included explicitly:
//
//   #include <GaryJellyfish.h>   needs FastLED
//   #include <GaryBubbleBus.h>   needs ESPAsyncWebServer + AsyncTCP

#include "GaryVersion.h"

#include "GaryLog.h"
#include "GaryMac.h"
#include "GaryMessage.h"
#include "GaryTimers.h"

#include "GaryRouter.h"
#include "GaryTown.h"
#include "GaryTrail.h"
#include "GaryComm.h"

#include "GaryBlink.h"
#include "GaryButton.h"
#include "GaryFootstep.h"

#include "GaryMood.h"
#include "GaryDmx.h"
#include "GaryPineapple.h"

#include "GaryConsole.h"
#include "GaryRelay.h"
#include "GaryShell.h"

#endif  // GARY_H
