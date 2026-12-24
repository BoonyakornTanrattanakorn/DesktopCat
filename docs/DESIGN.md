# DesktopCat design document

Status: implemented with placeholder art and sounds, 2026-12-24
Platform: Windows 10 1809+ and Windows 11, x64

DesktopCat is a small cat that lives on the Windows desktop, behind your open windows. It wanders around the desktop in a 2.5D view, sleeps, grooms, chases a ball or a laser dot, can be picked up and dropped, and turns into a huge cat for a short while if you put it in a pot.

**What it must be:** charming within the first ten seconds, never in the way of real work, and light enough to leave running all day.

**What it is not:** a chore. There is no hunger, no health, no punishment for ignoring it, and no nagging notifications.

![Original sketch](sketch.png)

### How the sketch was read

| Sketch element | Interpretation |
|---|---|
| Long bar at the bottom | The taskbar |
| Tall shape on the left | The area where the desktop icons are. Context only, not an object in the game. |
| Cats at different heights on the screen | The cat can be anywhere on the desktop, not only on the taskbar |
| Red cat, held at the back | Dragging. The cat hangs from its back with an arched body and dangling legs. |
| Red arrow into the green pot | Dropping the held cat into the pot. |
| Green burst, blue cloud with sparkles | The pot pops and a smoke cloud appears beside it. |
| Arrow from the cloud to the large cat | The big cat falls out of the smoke onto the floor. |
| Blue ball, small cat, blue cat | The ball lands near the cat, and the cat grabs it and plays. |

### Decided so far

- The world is 2.5D, not a side view.
- The cat stays behind application windows. It is only visible on the bare desktop.
- The art is pixel art.
- The cat is a simple black cat with a white outline, purely black and white, with smooth, rounded shapes. Its face is only round white eyes and whiskers.
- The big cat is the same cat enlarged, with no separate drawings.

## 1. Scope

Items marked **R** come from the request. Items marked **I** are inferred, and each can be cut without breaking the rest.

| # | Feature | Source | Milestone |
|---|---|---|---|
| 1 | Idle behaviour: sit, walk, sleep, groom | R | M1 |
| 2 | Pick up and drop the cat with the mouse | R | M1 |
| 3 | 2.5D movement with height, shadows, landing and gentle throws | I | M1 |
| 4 | Tray icon and menu, exit, pause, start with Windows | I | M1 |
| 5 | Ball: drag, throw, bounce; the cat plays when it is near | R | M2 |
| 6 | Laser: the cat follows and attacks it | R | M2 |
| 7 | Pot: smoke, big cat, return to normal | R | M3 |
| 8 | Sound effects, volume, mute | R | M4 |
| 9 | Petting and poking | I | M4 |
| 10 | Pause and mute during fullscreen apps | I | M4 |
| 11 | Energy and playfulness drives | I | M2 |
| 12 | Resting where you can see it and where it does not cover icons | I | M1 for windows, M5 for icons |
| 13 | Multiple monitors and mixed DPI | I | M5 |

**Out of scope for v1:** several cats, custom skins, macOS or Linux, online features, feeding, desktop icon interaction.

## 2. World model

The desktop is a **floor seen from the front and slightly above**, as in many 2D adventure games. The cat walks left, right, away from you (up the screen) and toward you (down the screen).

```text
        far  (top of the screen)
   +--------------------------------------+
   | [icon]                 cat, held     |
   | [icon]                   |  height   |
   | [icon]      pot          |           |
   |                       ( shadow )     |   the shadow marks the
   |      ball                            |   true floor position
   +--------------------------------------+
   |               taskbar                |
        near (bottom of the screen)
```

Every object has three coordinates:

| Coordinate | Meaning |
|---|---|
| `x` | Left to right |
| `y` | Depth on the floor: small is far away, large is close to you |
| `z` | Height above the floor, 0 when standing |

- **On screen,** an object is drawn at `(x, y − z)` and its shadow at `(x, y)`. The shadow is what makes height readable, so everything that can leave the floor has one. It gets smaller and fainter with height.
- **Overlap:** objects closer to you, with larger `y`, are drawn in front.
- **Depth is foreshortened:** movement up or down the screen runs at 0.6× the sideways speed. Distances in this document are measured on the floor, so a "250 px radius" looks like a flattened ellipse on screen.
- **No perspective scaling:** the cat has the same size near and far. This keeps the pixels crisp and leaves size as the pot's special effect.
- **Units:** logical pixels at 96 DPI. They are multiplied by the primary monitor's DPI scale only when drawing.
- **Floor area:** the work area of the monitor, which excludes the taskbar. At the lowest position the cat stands right on the edge of the taskbar, as in the sketch.
- **Edges:** the ball bounces off all four sides of the floor. The cat turns around.
- **Nothing is ever lost.** Any object that ends up outside the floor is moved to the nearest point inside it.

### Icons and application windows

Everything in the game sits in one layer: **in front of the desktop icons and behind every application window.** A window simply hides whatever is behind it, so the cat never covers your work.

The cat knows which parts of the desktop are visible and prefers them:

- **It strolls and rests in visible places.** For sitting, grooming and sleeping it picks a patch of bare desktop, near the taskbar if there is a choice, and not on top of icons.
- **If a window covers its resting place,** it gets up after 10 s and moves to a visible one.
- **If windows cover the whole desktop,** it stays where it is and is hidden. It makes no sound while hidden.
- **These rules apply only to its own choices.** Toys and dragging can bring it behind a window, and it stays where you drop it for at least 30 s.
- **Show Desktop (Win+D)** reveals the cat like the icons.

### Objects

| Object | Size on screen | Behaviour |
|---|---|---|
| Cat, normal | about 96 px wide | Everything in section 3 |
| Cat, big | about 192 px wide | Section 5 |
| Ball | 32 px | Draggable, throwable, bounces and rolls in any direction |
| Pot | about 112 px wide | Draggable, stands where it is dropped. The cat walks around it and the ball bounces off it. |
| Laser dot | 12 px | A spot on the floor at the cursor, cannot be clicked |
| Shadows | Fits the object | One each for cat, ball and pot, cannot be clicked |
| Smoke | up to 256 px | Short effect, cannot be clicked |

## 3. Cat behaviour

### 3.1 Three layers

1. **Behaviour state:** the one thing the cat is doing now (section 3.3).
2. **Size:** `Normal` or `Big`. This is a modifier, not a state, so a big cat can still walk, sleep, play and be dragged.
3. **Drives:** two slow numbers from 0 to 100 that influence what it chooses next.

| Drive | Goes up | Goes down | Effect |
|---|---|---|---|
| Energy | +5/min asleep | −1.5/min awake, −10/min chasing | Low energy makes sleep likely. Below 15 it ignores toys. |
| Playfulness | +3/min when not playing | −15/min playing | High values make it chase from further away and start games itself |

With these rates a full cat gets sleepy after roughly 45 minutes of quiet, naps for 10 to 15 minutes, and tires of one toy after about 5 minutes. The drives are never shown to the user. The cat's behaviour shows them.

### 3.2 State overview

```mermaid
stateDiagram-v2
    [*] --> Falling: app starts
    Falling --> Landing: touches the floor
    Falling --> InPot: falls into the pot
    Landing --> Autonomy

    Autonomy --> Petted: cursor strokes the cat
    Petted --> Autonomy: strokes stop

    Autonomy --> BallPlay: ball comes near
    BallPlay --> Autonomy: bored, tired or ball gone

    Autonomy --> LaserHunt: laser on
    BallPlay --> LaserHunt: laser on
    LaserHunt --> Searching: laser off
    Searching --> Autonomy: gives up

    Autonomy --> Held: picked up
    BallPlay --> Held: picked up
    LaserHunt --> Held: picked up
    Held --> Falling: released
    Held --> InPot: released over the pot
    InPot --> Falling: pops out big
```

`Autonomy` is a group: Sit, Walk, Groom, Sleep, Watch cursor and so on.

### 3.3 State list

**Autonomy**

| State | What it looks like | Lasts | Ends early when |
|---|---|---|---|
| Sit | Blinks, tail flicks | 4–12 s | Any stimulus |
| Walk | Strolls to a random point on the floor, 60 px/s | Until arrival | Any stimulus |
| Groom | Licks a paw, wipes its face | 4–8 s | Any stimulus |
| Sleep | Yawns, curls up, breathes slowly, `Zzz` | At least 5 min, then until energy reaches 90 and the user is active | Picked up, hit by the ball, clicked, laser on it for 1.5 s |
| Stretch | Always plays after waking normally | 1 s | Any stimulus |
| Watch cursor | Head follows the cursor if within 300 px | 3–8 s | Any stimulus |
| Zoomies | Sprints between random points for no reason | 3–5 s | Any stimulus |

**Play**

| State | What it looks like | Next |
|---|---|---|
| Notice | Ears up, turns to the toy, 0.3 s | Chase |
| Chase | Runs at 260 px/s toward the toy | Stalk, Swat or Pounce |
| Stalk | Crouches and wiggles, 0.4–0.9 s | Pounce |
| Swat | Paw hit, sends the ball away | Chase or Hold ball |
| Hold ball | Lies down hugging and kicking the ball, 2–4 s | Swat, or bored |
| Pounce | Short leap onto the target | Swat or Chase |
| Paws up | Stands on hind legs or hops, reaching for a ball you are holding | Chase |
| Searching | Laser vanished. Looks left and right, `?` | Autonomy |

Stalk, Swat, Hold ball and Pounce are drawn from the side only. The cat therefore approaches a point to the **left or right** of its target and then attacks sideways, which also keeps the toy visible.

**Physical and reactions**

| State | What it looks like | Next |
|---|---|---|
| Held | Hangs from its back and swings with cursor movement, shadow below | Falling or In pot |
| Falling | Legs out, tail up | Landing or In pot |
| Landing | Squash and recover, always on its feet | Autonomy |
| Startled | Jumps with fur up, 0.5 s | Falling or Autonomy |
| Petted | Eyes closed, purrs, hearts | Autonomy |
| In pot | Hidden inside the pot, see section 5 | Falling, now big |

### 3.4 What wins when several things happen

The highest matching row wins. A state is interrupted only by a **higher** row, which prevents flickering between behaviours. Sleep is the exception: only the triggers in its own row above wake the cat, so a ball rolling past does not.

| Priority | Trigger |
|---|---|
| 1 | In pot (cannot be interrupted) |
| 2 | Held by the mouse |
| 3 | Falling, landing |
| 4 | Startled |
| 5 | Laser |
| 6 | Ball |
| 7 | Petted |
| 8 | Autonomy |

### 3.5 Choosing the next idle action

When an autonomy action finishes, the next one is a weighted random pick. The same action is never picked twice in a row, except Sit.

| Action | Weight |
|---|---|
| Sit | 30 |
| Walk | 25 |
| Groom | 15 |
| Watch cursor | 10 if the cursor is within 300 px, else 0 |
| Sleep | `max(0, 60 − energy) × 2`, doubled between 22:00 and 06:00 |
| Go play with the ball | 20 if the ball is out and playfulness > 60, else 0 |
| Zoomies | 2 if playfulness > 80 and energy > 50, else 0 |

If the user has not touched the mouse or keyboard for 5 minutes, the cat goes to sleep. This suits the mood and keeps the app nearly free while nobody is watching.

## 4. Interactions

### 4.1 Mouse on the cat

| Input | Result |
|---|---|
| Press and move more than 4 px | Pick up. The cat hangs from the cursor by its back, 60 px above the floor, with its shadow showing where it will land. |
| Release | The cat drops onto its shadow. If the cursor was moving, it is tossed in that direction, capped at 900 px/s. |
| Click without moving | Poke: turns to look and meows. Three pokes in 3 s and it walks off annoyed. |
| Stroke: 3 direction changes over the cat within 1.5 s, no button | Petting: purrs for as long as strokes continue |
| Right-click | Same menu as the tray icon |

Picking up a sleeping cat startles it awake first.

### 4.2 Ball

- Drag it with the mouse. While held it floats 60 px above its shadow, like the cat.
- Release velocity comes from the last 80 ms of movement, capped at 2500 px/s. Moving the mouse sideways throws it across the floor, moving up throws it away from you, and moving down throws it toward you.
- A throw also gets an upward speed of 35% of its floor speed, so it flies in an arc.
- It bounces off the floor and edges with 60% of its speed, rolls, and stops.
- **"Near the cat" means within 250 px**, growing to 500 px at full playfulness. A moving ball counts at once. A still ball only attracts a cat with playfulness above 60.
- The cat cannot take the ball while you hold it. It follows the ball's shadow and reaches or hops up at it.
- A swat sends the ball toward open floor. If there is less than 200 px of room ahead, the cat hooks it out in another direction, and it reaches further for a ball wedged between the pot and an edge.
- A play session ends when playfulness drops below 20, energy drops below 15, or the ball has been out of reach for 5 s.

### 4.3 Laser

- Toggled from the menu or with `Ctrl+Alt+L`. The red dot follows the cursor.
- The dot never receives clicks, so **the mouse keeps working normally** while the laser is on.
- The dot lies on the floor, so the cat can reach it anywhere on the desktop.
- The cat runs toward it in any direction, stalks within 120 px, then pounces.
- When it lands on the dot, it traps it with both paws, lifts them, and finds the dot gone. It chases again once the dot moves 60 px.
- After about 60 s it tires, sits down and only follows with its head for 30 s.
- When the cursor is over an application window, the dot is hidden and the cat searches for it, as if it had been switched off.
- The laser switches itself off after 2 minutes without cursor movement.

### 4.4 Pot

- Drag it anywhere on the desktop. It is lifted 60 px while held and lands where you release it.
- While a held cat is over the mouth, the pot wobbles to show it is a valid target.
- Releasing the cat within 48 px of the mouth, or tossing it so that it comes down into the mouth, starts the transformation.

### 4.5 Menu

Ball · Laser · Pot (each toggles on or off) — Call the cat — Volume · Mute — Size: small, medium, large — Click-through — Hide — Start with Windows — Exit

- **Call the cat** makes it run to the cursor, or to the nearest visible spot if the cursor is over a window. It is also the way to find a cat that is hidden.
- **Click-through** (`Ctrl+Alt+C`) makes every object ignore the mouse, for when the cat is sitting on an icon you need.
- **Hide** (`Ctrl+Alt+H`) hides everything and stops all timers.

All three shortcuts can be changed or disabled in the settings file. If another app already owns one, DesktopCat leaves it unbound and shows that in the menu.

### 4.6 First run

The ball and pot are already on the floor near the bottom right, and the cat drops in from above beside them, its shadow growing first. There is no tutorial. The pot wobbling when the cat is carried near it is the hint.

## 5. Pot transformation

| Time | Event |
|---|---|
| 0.0 s | The cat drops in. The pot squashes. |
| 0.3–1.5 s | The pot shakes harder and harder, ears peeking out |
| 1.5 s | Pop. Flash and sparkles from the pot, and a smoke cloud appears in the air beside it, on the side with more space |
| 1.65 s | The big cat falls out of the smoke onto the floor below it |
| On landing | Heavy thud. The ball and pot hop slightly if within 300 px. |
| +20 s | Big for 20 s from landing |
| Last 2 s | Wobbles between sizes as a warning |
| End | A smaller puff of smoke, normal size, looks at itself confused |

**A big cat:**

- is the same cat drawn at 2× size, with a larger shadow and sounds pitched down to about 70%
- walks at 0.8× speed and lands heavily
- hits the ball twice as hard
- otherwise does everything the normal cat does

## 6. Edge cases

| Situation | Decision |
|---|---|
| Big cat put into the pot | It does not fit. It bonks off the rim and the pot wobbles. The timer is not extended. |
| Big timer ends while held or falling | Wait, then shrink after landing |
| Pot dragged while the cat is inside | Allowed. The cat pops out wherever the pot is. |
| Pot hidden while the cat is inside | The transformation finishes first, then the pot disappears |
| Ball comes down into the pot | The pot spits it back out |
| Ball rolls to a stop hidden behind the pot | It is nudged out to the side, so it can always be grabbed |
| Cat behind the pot | Allowed while moving. It never chooses a resting place hidden there. |
| Ball hits a sleeping cat | Startled, then plays if it has the energy, otherwise goes back to sleep |
| Ball hidden during play | Same as the laser vanishing: Searching, then Autonomy |
| Ball and laser both active | The laser wins. The ball stays where it is. |
| Laser on while the cat has energy below 15 | Follows with its head only |
| Laser over the taskbar or a monitor the cat cannot reach | The cat runs to the nearest point on its floor |
| Monitor unplugged, resolution or taskbar changes | Recalculate the floor. Anything outside moves to the nearest point inside. |
| Taskbar set to auto-hide | The floor reaches the screen edge. The taskbar may briefly cover the cat's feet. |
| Taskbar at the top or side | The floor is still the work area, whatever its shape |
| Mouse capture lost while dragging | Treated as a release with no velocity |
| Window covers a toy during play | The ball counts as out of reach after 5 s. The laser counts as switched off. |
| Object dragged behind a window | Allowed. It follows the cursor out of sight and lands there. "Call the cat" and the menu bring things back. |
| Fullscreen game, video or presentation | Hide, mute and pause. Return 2 s after it ends. |
| PC locked, asleep or display off | Pause the simulation. Elapsed time is not simulated afterwards. |
| App started twice | The second copy tells the first to call the cat, then exits |

## 7. Technical design

### 7.1 Main decision: one small window per object

Two ways to draw on the desktop were tested on the development PC (2560×1440, 100% scaling) with a throwaway program that animated a 128 px sprite using `UpdateLayeredWindow`:

| Approach | Rate | CPU (one core) | Time per update | Private memory |
|---|---|---|---|---|
| **One 256×256 window** | 30 fps | **0.6%** | 0.6 ms | 1.4 MB |
| **One 256×256 window** | 60 fps | **0.9%** | 0.6 ms | 1.3 MB |
| Fullscreen overlay | 30 fps | 3.4% | 5.6 ms | 15.2 MB |
| Fullscreen overlay | 60 fps | 10.0% | 6.0 ms | 15.2 MB |

These were single 5-second runs, so read them as orders of magnitude. They cover this process only and not the Windows compositor's share.

**Decision:** each visible object is its own small borderless layered window. Beyond being cheaper:

- Transparent pixels pass clicks to whatever is underneath, and opaque pixels receive them. The test confirmed both, so no global mouse hook is needed.
- Showing the window did not take keyboard focus.
- A window placed directly above the desktop's icon window sits below every application, which is the layer the cat needs. Asking Windows for the very bottom (`HWND_BOTTOM`) sometimes put it under the desktop, so the app inserts itself right above the icon window instead.

**Cost of this choice:** effects that span objects must be split between windows, and draw order must be managed. All shadows are at the back, then cat, ball and pot sorted by depth, then smoke, sparkles, the emote bubble and the laser dot. The order is sent to Windows only when it changes. There are 10 windows, most of them hidden most of the time. In the pot, the cat is simply hidden and the pot plays its own "ears peeking out" animation.

### 7.2 Language and libraries

**Decision:** C++20 with the plain Win32 API, built with CMake and MSVC, which is already installed as Build Tools 2026. It produces a single `.exe` with the C++ runtime linked in and no third-party runtime libraries.

| Option | Why not |
|---|---|
| Rust with `windows-rs` | Equally light, and a good second choice. Most of this app is Win32 calls, which are more direct in C++. |
| C# with WPF | Quicker UI work, but needs the .NET runtime and more memory for an app that has almost no UI |
| Godot | Best animation tooling, but ships a full engine and a GPU context for a few sprites |
| Electron | A whole browser per cat. Fails the "lightweight" requirement. |

If animation tooling turns out to matter more than footprint, Godot is the alternative to reconsider, and that should happen before M1.

### 7.3 Structure

```mermaid
flowchart LR
    subgraph Platform [Platform: Win32 only]
        Input[Mouse, hotkeys, tray]
        Surfaces[Monitors, windows, icons]
        Render[Sprite windows]
        Audio[XAudio2]
    end
    subgraph Core [Core: no Win32 code]
        World[World and physics]
        Brain[Cat brain]
        Anim[Animation player]
    end
    Input --> World
    Surfaces --> World
    World --> Brain
    Brain --> World
    Brain --> Anim
    Anim --> Render
    World --> Render
    Brain -- sound events --> Audio
    World -- sound events --> Audio
```

The **core knows nothing about Windows**. It receives cursor data, the floor area and a list of occupied rectangles, takes a time step and a seeded random generator, and returns positions, animation frames and sound events. It can therefore be tested without a screen.

```text
DesktopCat/
  CMakeLists.txt
  docs/
  assets/            source art and sounds
  tools/             generators for placeholder art and sounds
  src/core/          world, physics, brain, animation, tuning constants
  src/platform/      window, input, surfaces, audio, tray, settings
  src/main.cpp
  tests/             core tests
```

### 7.4 Main loop

A single thread waits for either a Windows message or the next deadline, and it never spins. Physics runs in fixed 1/60 s steps. A fast ball covers about 40 px per step, so its whole path is checked against the pot and the edges.

| Situation | Updates per second |
|---|---|
| Dragging, falling, ball or laser in motion | 60 |
| Walking, grooming, smoke | 30 |
| Sitting | 6–10, only when the frame changes |
| Sleeping | 2 |
| Hidden, locked or fullscreen app | 0 for drawing, one check per second |

A window is redrawn only if its frame, size or position changed.

### 7.5 Windows integration

| Need | Approach |
|---|---|
| Object windows | `WS_EX_LAYERED`, kept directly above the desktop's icon window, `TOOLWINDOW` (not in Alt+Tab), `NOACTIVATE` (never takes focus) |
| Click-through objects | Add `WS_EX_TRANSPARENT` to the laser, the smoke, the shadows, and everything in click-through mode |
| Dragging | `SetCapture` on mouse down |
| Laser and petting | `GetCursorPos` once per update, only when needed |
| Shortcuts | `RegisterHotKey`. No keyboard or mouse hooks, which also avoids antivirus and anti-cheat suspicion. |
| Floor | `GetMonitorInfo` work area, refreshed on display, DPI and settings change messages |
| Show Desktop | If the desktop is found in front of the cat, the windows are lifted until another app is active |
| Space covered by windows | `EnumWindows` with `DWMWA_EXTENDED_FRAME_BOUNDS`, skipping cloaked and minimised windows. Checked twice per second, once per second while the cat sleeps. |
| Icon positions | The shell's `IFolderView` interface for the desktop, read only. If it fails, icons are ignored. |
| Fullscreen detection | `SHQueryUserNotificationState`, plus a check whether the foreground window covers its monitor |
| Start with Windows | Per-user `Run` registry key, off by default |

**Privacy:** the app reads window and icon positions only, never titles, file names or contents. It makes no network connections.

### 7.6 Settings

Stored in `%APPDATA%\DesktopCat\settings.ini`: volume, mute, size, visible objects, their last positions, shortcuts and big-cat duration. A missing or broken value falls back to its default. Drives are not saved, so the cat always starts rested.

### 7.7 Performance budget

Checked on the development PC at the end of each milestone.

| Measure | Limit | Measured 2026-12-24 |
|---|---|---|
| Executable with all assets | 10 MB | 1.3 MB |
| Private memory | 30 MB | 12 MB |
| CPU asleep | 0.1% of one core | Not measured |
| CPU idle | 0.5% of one core | 0.33–0.45% |
| CPU during play | 5% of one core, with cat, ball and both shadows moving | 1.9% in the drawing test at 60 fps, not measured in the full app |
| Start to visible cat | 0.5 s | Not measured |

## 8. Art

The full drawing list for the artist is in [ART_ASSETS.md](ART_ASSETS.md).

**Style:** pixel art, seen from slightly above to match the 2.5D floor. The pot shows its open mouth as an ellipse. Frames are 128×128 with the cat about 100 px wide, feet on a fixed baseline, drawn facing right and mirrored in code for left. Walk and run also have versions facing toward and away from you, while every other animation uses the side view only. The art is drawn at the size it has on a normal screen, so curves look smooth: normal is 1×, big is 2×, and the shrinking wobble passes through 1.5×. Whole-number scales stay crisp, and half steps blend neighbouring pixels. These factors apply at 100% display scaling and the medium size setting.

| Animation | Frames | | Animation | Frames |
|---|---|---|---|---|
| Sit | 6 | | Hold ball | 4 |
| Walk: side, toward, away | 18 | | Paws up | 4 |
| Run: side, toward, away | 18 | | Hop | 3 |
| Yawn and curl up | 6 | | Held | 4 |
| Sleep | 4 | | Fall | 2 |
| Stretch | 6 | | Land | 3 |
| Groom | 8 | | Startled | 3 |
| Look poses | 3 | | Petted | 4 |
| Notice | 2 | | Confused | 4 |
| Stalk | 4 | | Peek from pot | 3 |
| Pounce | 5 | | Swat | 5 |

That is 119 cat frames. Ball (4), pot (8), smoke (8), sparkles (4), laser dot (2) and emotes `Zzz ♥ ! ?` (8) add 34, for **153 frames, about 9 MB uncompressed**. Shadows are generated in code. The big cat needs no extra drawings.

M1 needs sit, walk, yawn, sleep, stretch, groom, held, fall and land. Development starts with placeholder art so that behaviour is not blocked by drawing.

## 9. Sound

XAudio2, which is part of Windows. Clips are short mono WAV files embedded in the executable, up to 8 at once. The audio device is closed after 5 s of silence so that it does not keep the hardware awake.

| Event | Sound | Notes |
|---|---|---|
| Poke, call | Meow | 4 variants |
| Picked up | Short surprised "mrrp" | 2 variants |
| Petted, sometimes asleep | Purr | Loop, fades in and out |
| Startled | Hiss or yelp | |
| Landing | Soft thump | Deep thud when big |
| Walk, run | Paw steps | Very quiet, run only by default |
| Swat, pounce | Whoosh and tap | |
| Ball bounce | Rubber bounce | Volume follows impact speed |
| Enter pot, shaking | Hollow clunk, rattle | |
| Transformation | Pop and sparkle | |
| Shrink | Descending poof | |

**Manners:**

- Default volume is 40%.
- Every clip varies its pitch by ±5%, and each event has a cooldown to stop repetition.
- **The cat stays nearly silent unless you interact with it.** Unprompted meows happen at most once every 10 minutes.
- Sound is off while hidden or while a fullscreen app is running.

All sounds and art must be original or carry a licence that allows redistribution. Sources are recorded in `assets/CREDITS.md`.

## 10. Starting values

Everything tunable lives in one file, `src/core/tuning.h`. These are first guesses to adjust by feel.

| Constant | Value |
|---|---|
| Gravity | 2400 px/s² |
| Maximum fall speed | 1800 px/s |
| Walk, run speed | 60, 260 px/s |
| Speed up and down the screen | 0.6× |
| Height while held | 60 px |
| Upward share of a throw | 35% |
| Resting strip when no desktop is free | 160 px |
| Drag threshold | 4 px |
| Toss cap, cat and ball | 900, 2500 px/s |
| Ball bounce | 0.6 |
| Ball notice radius | 250–500 px |
| Laser stalk distance | 120 px |
| Pot capture radius | 48 px |
| Big size, duration | 2×, 20 s |

## 11. Milestones

Each one ends with something that can be run and judged. M1 to M4 are built. M5 is built, but has only run on one monitor at 100% scaling. M6 waits for the final art.

| | Delivers | Done when |
|---|---|---|
| **M1 A cat exists** | Sprite windows, loop, 2.5D floor with shadows and depth order, sit, walk, sleep, groom, drag, tray menu | It can run for a working day without getting in the way |
| **M2 It plays** | Ball, laser, drives, priorities | Throwing the ball near it reliably starts play, and it gets bored by itself |
| **M3 It gets big** | Pot, smoke, size modifier | Every pot case in section 6 behaves as written |
| **M4 It feels alive** | Sound, petting, poking, fullscreen handling | It never makes a sound or appears over a fullscreen game or video |
| **M5 It fits any desktop** | Icon avoidance, multiple monitors, mixed DPI | It survives monitors being added, removed and rescaled, and never sleeps on an icon if there is free space |
| **M6 Release** | Final art, settings polish, signed or packaged build | Budget met and a clean install works on a second PC |

## 12. Testing

**Automated, on the core:**

- Every row of the priority table, and every section 6 case that does not depend on Windows.
- A fast ball never passes through the pot or leaves the floor.
- Objects are always drawn in depth order, and every airborne object lands exactly on its shadow.
- Random-input soak: 24 simulated hours with random drags, throws, laser and floor changes. The cat must never leave the floor, get stuck in one state, or stay big.

**By hand, each milestone:**

- Clicking just beside the cat reaches the icon or desktop underneath.
- The cat is never in front of an application window, and is visible after Win+D.
- Typing in another app is never interrupted by anything the cat does.
- 100%, 150% and mixed scaling; taskbar at the bottom and on auto-hide; unplugging a monitor.
- Memory after 8 hours is within 2 MB of memory after 10 minutes.

`DesktopCat.exe --log <file>` records every state change with position and drives.

### Acceptance for the original requirements

| Requirement | Passes when |
|---|---|
| Idle | Left alone for 10 minutes, the cat sits, walks and grooms, and sleeps once energy is low |
| Play, ball | The ball can be dragged and thrown. Rolling within 250 px of an awake, rested cat starts play within 1 s. |
| Play, laser | The cat follows the dot in every direction, anywhere on the desktop, and pounces when it reaches it, while the mouse still works normally |
| Drag | The cat can be picked up from any state except In pot, and lands on its shadow when released |
| Pot | Putting the cat in gives smoke, then a big cat, then normal size after about 20 s |
| Sound | Every event in section 9 is audible and can be muted |
| Lightweight | Section 7.7 budget is met |

## 13. Risks

| Risk | Plan |
|---|---|
| Art is the largest job: 153 frames | Placeholders first. The M1 set is small. Consider licensed sprites if drawing stalls. |
| The cat annoys the user while working | Click-through and hide shortcuts, quiet sound rules, and it never appears in front of a window |
| Height and depth look alike on a flat screen | Shadows from M1 onward, and a fixed lift height while dragging |
| Show Desktop (Win+D) or a Windows update changes the layer order | The layer is checked twice per second and repaired |
| Users with maximised windows rarely see the cat | Accepted. It is part of living on the desktop. |
| Several windows slide out of step when moving together | Each object is one self-contained sprite. Update all windows in the same tick. |
| Windows SmartScreen warns about an unsigned download | Acceptable for personal use. Sign the build if it is shared publicly. |

## 14. Open questions

None of these block M1. Work starts with the defaults.

| # | Question | Default |
|---|---|---|
| Q1 | Is 20 seconds the right length for "a brief period"? | 20 s, adjustable |
| Q2 | Should the pot and ball always be on screen, or appear only when asked for? | Always, each can be hidden |
| Q3 | Is this for personal use or for release? | Personal. Affects signing, licences and an installer. |
