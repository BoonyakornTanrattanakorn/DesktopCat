// Every value worth adjusting by feel lives here.
// Units: logical px (96 DPI), seconds. Lengths tied to an object's size are
// for the medium size setting and get multiplied by World::bodyScale().
#pragma once

namespace dc::tune {

// Simulation
inline constexpr float kStep = 1.0f / 60.0f;
inline constexpr float kMaxFrame = 1.0f;        // longest real time simulated in one update

// 2.5D floor
inline constexpr float kDepth = 0.6f;           // screen px of depth per floor px
inline constexpr float kGravity = 2400;
inline constexpr float kMaxFall = 1800;

// Cat movement
inline constexpr float kWalkSpeed = 60;
inline constexpr float kRunSpeed = 260;
inline constexpr float kBigSpeedFactor = 0.8f;

// Dragging
inline constexpr float kDragThreshold = 4;
inline constexpr float kHoldHeight = 60;        // height of a held object above its shadow
inline constexpr float kThrowWindow = 0.080f;   // mouse history used for release velocity
inline constexpr float kCatTossCap = 900;
inline constexpr float kBallThrowCap = 2500;
inline constexpr float kThrowLift = 0.35f;      // share of floor speed that becomes upward speed
inline constexpr float kCatGrabAboveFeet = 96;  // the held cat hangs this far below the cursor
inline constexpr float kPokeAnnoyCount = 3;
inline constexpr float kPokeAnnoyWindow = 3;

// Petting
inline constexpr int kStrokeTurns = 3;
inline constexpr float kStrokeWindow = 1.5f;

// Ball
inline constexpr float kBallRadius = 16;
inline constexpr float kBallBounce = 0.6f;
inline constexpr float kBallFriction = 350;     // px/s^2 while rolling
inline constexpr float kBallNoticeNear = 250;   // at playfulness 0
inline constexpr float kBallNoticeFar = 500;    // at playfulness 100
inline constexpr float kBallStillPlayfulness = 60;
inline constexpr float kSwatSpeedMin = 250, kSwatSpeedMax = 600;
inline constexpr float kSwatStretch = 1.2f;  // seconds without getting closer before the cat reaches further
inline constexpr float kSwatRoom = 200;  // free floor a swat aims for
inline constexpr float kBallUnreachable = 5;

// Laser
inline constexpr float kStalkDistance = 120;
inline constexpr float kLaserRechase = 60;
inline constexpr float kLaserTire = 60, kLaserRest = 30;
inline constexpr float kLaserAutoOff = 120;

// Pot
inline constexpr float kPotHalfWidth = 56, kPotHalfDepth = 20;  // footprint, screen px
inline constexpr float kPotMouthHeight = 80;
inline constexpr float kPotCapture = 48;
inline constexpr float kPotShakeStart = 0.3f, kPotBurst = 1.5f, kPotSpawn = 1.65f;
inline constexpr float kPotSmokeSide = 170, kPotSmokeHeight = 160;
inline constexpr float kBigFactor = 2, kBigSeconds = 20, kBigWarning = 2;
inline constexpr float kThudRadius = 300;

// Drives, per minute
inline constexpr float kEnergySleep = 5, kEnergyAwake = -1.5f, kEnergyChase = -10;
inline constexpr float kPlayRest = 3, kPlayPlaying = -15;
inline constexpr float kEnergyExhausted = 15, kPlayBored = 20;
inline constexpr float kSleepMin = 300, kWakeEnergy = 90;
inline constexpr float kUserIdleSleep = 300;

// Resting manners
inline constexpr float kRestStrip = 160;        // lowest part of the floor
inline constexpr float kCoveredPatience = 10;   // seconds before leaving a covered place
inline constexpr float kStayAfterDrop = 30;

// Body sizes, screen px, normal cat
inline constexpr float kCatWidth = 96, kCatHeight = 80;

}  // namespace dc::tune
