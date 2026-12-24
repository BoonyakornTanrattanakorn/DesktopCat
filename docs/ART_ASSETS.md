# DesktopCat art list

Everything that needs to be drawn for DesktopCat, a small black-and-white pixel-art cat that lives on the Windows desktop. It wanders between the icons, sleeps, plays with a ball, chases a laser dot, can be picked up with the mouse, and turns into a giant cat for 20 seconds if you put it in a magic pot.

**Total: 37 sprite files with 153 frames, plus 1 app icon in 4 sizes.**

The game already runs with rough placeholder art. Each file you deliver simply replaces the placeholder with the same name, so you can work in any order and see the result immediately ([how to test](#8-how-to-test-your-art-in-the-game)).

**Using Gemini?** Sections 1 to 10 describe the finished files. [Section 11](#11-making-the-art-with-gemini) has the steps and a ready-to-paste prompt for every file.

![Client's sketch](sketch.png)

The sketch shows the idea, not the style: the cat dangles from its back when held (red), goes into the pot (green), and drops out of a puff of smoke as a giant cat. The small cat at the bottom right plays with the ball (blue).

## 1. Rules for every file

| Rule | Value |
|---|---|
| Format | PNG, 32-bit RGBA, transparent background |
| Layout | One animation per file, frames side by side in **one horizontal row**, no gaps, no borders |
| Frame size | Square. The size is given for each file. A 6-frame animation with 128×128 frames is a 768×128 image. |
| Frame count | Exactly as listed. The game rejects a file with a different size. |
| Edges | Hard pixels only: every pixel is fully opaque or fully transparent. No soft edges, no anti-aliasing to transparent. |
| Scale | Draw at 1×. That is also the size on a normal screen. The giant cat is shown at 2×. |
| Curves | Smooth and even. Avoid visible steps, bumps and single stray pixels. |
| Direction | Side views **face right**. The game mirrors them for left. |
| Shadows | **Do not draw ground shadows.** The game adds them. |
| File names | Lower case, exactly as listed |

Transparent pixels also decide what can be clicked: the user grabs the cat by its opaque pixels. Avoid holes inside the body.

## 2. Look and view

- **View:** from the front and slightly above, about 30 degrees, like classic top-down adventure games. You see a little of the top of the cat's head and back. The desktop is the floor.
- **Mood:** cute, round and a bit silly. Large head, short legs, expressive ears and tail. Expressions must read at this small size on a busy screen, so favour clear silhouettes over detail.
- **Must work on any wallpaper:** the background may be white, black or a photo. Everything has an even outline of 2 pixels all around: **white for the cat, dark for the pot, the ball and the emotes.**
- **Palette:** exactly 2 colours for the cat, black `#000000` and white `#FFFFFF`. Up to 32 for everything together. Please include the palette with the source files.
- **The cat is a simple black cat with a white outline, purely black and white.** One flat, solid black shape with smooth, rounded curves: large round head, small pointed ears, small feet, long thin tail. No markings, shading, texture or grey.
- **The face is only eyes and whiskers:** big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, 2 pixels thick. No nose, no pink ears, no paw pads. Closed eyes are thin white curves. The mouth is visible only in the yawn, as a plain white oval.
- **No lines inside the black cat.** The silhouette alone shows the pose, so let legs and tail stand clear of the body.
- **The giant cat needs no drawings.** It is the same art enlarged, so please avoid single-pixel noise that would look rough at 2×.

## 3. Cat frame template

All cat and pot frames are **128×128** and share the same reference points. Pixels are counted from 0 at the top left.

```text
      0              64            127
    0 +---------------+--------------+
      |                              |
   24 |               x  hold point  |   only for cat_held: top of the back
      |                              |
   40 |        ~ ~ top of head ~ ~   |   about here when standing or sitting
      |                              |
      |         ( cat body )         |
      |                              |
  119 |________ feet stand here _____|   lowest opaque row for a standing cat
  120 |          8 empty rows        |
  127 +------------------------------+
```

- **Feet:** the lowest pixels of a standing cat are on **row 119**. Rows 120 to 127 stay empty.
- **Centre:** the middle of the body is on **column 64**. The body must not drift sideways between frames, because the game moves the cat.
- **Size:** about 100 px wide and 80 px high including tail when walking, and about 80 px wide and 80 px high when sitting. Keep the same volume in all animations.
- **Space:** leave at least 4 empty pixels to the left, right and top of the frame.

## 4. Cat animations: 25 files, 116 frames

All frames are 128×128. "Loop" means the last frame leads back into the first. "Once" means it plays through and stops on the last frame.

### 4.1 Batch A: the basics, needed first

| File | Frames | Speed | Plays | Description |
|---|---|---|---|---|
| `cat_sit.png` | 6 | 6 fps | Loop | Sits turned slightly to the right, looking ahead. Mostly still: the tail tip flicks, one blink. **This is the reference pose for size and style.** |
| `cat_walk_side.png` | 6 | 10 fps | Loop | Relaxed walk to the right, tail up. Walks in place. |
| `cat_walk_toward.png` | 6 | 10 fps | Loop | Walks toward the viewer, down the screen. Face visible. |
| `cat_walk_away.png` | 6 | 10 fps | Loop | Walks away from the viewer, up the screen. Back of the head and tail visible. |
| `cat_yawn.png` | 6 | 6 fps | Once | From sitting: big yawn, then lies down and curls up. The last frame matches the first frame of `cat_sleep`. |
| `cat_sleep.png` | 4 | 2 fps | Loop | Curled into a ball, tail around the body, slow breathing. Very calm, since this is on screen the longest. |
| `cat_stretch.png` | 6 | 6 fps | Once | Wakes up: front paws forward, back end up, big stretch, then back to standing |
| `cat_groom.png` | 8 | 8 fps | Loop | Sits, licks a front paw (no tongue visible), wipes it over its ear |
| `cat_held.png` | 4 | 6 fps | Loop | Held by the back, as in the red part of the sketch. The body hangs in an arch from the **hold point (column 64, row 24)**, legs and tail dangling and swinging slightly. Paws end near row 119. Expression: resigned. |
| `cat_fall.png` | 2 | 8 fps | Loop | In the air, legs spread, tail up, wide eyes |
| `cat_land.png` | 3 | 12 fps | Once | Squashed on impact, recovers, standing |

### 4.2 Batch B: playing

| File | Frames | Speed | Plays | Description |
|---|---|---|---|---|
| `cat_run_side.png` | 6 | 14 fps | Loop | Full gallop to the right, body stretching and gathering |
| `cat_run_toward.png` | 6 | 14 fps | Loop | Gallop toward the viewer |
| `cat_run_away.png` | 6 | 14 fps | Loop | Gallop away from the viewer |
| `cat_notice.png` | 2 | 6 fps | Once | Standing, suddenly alert: ears up, eyes wide, looking right |
| `cat_stalk.png` | 4 | 10 fps | Loop | Crouched low facing right, eyes fixed ahead, back end wiggling before the jump |
| `cat_pounce.png` | 5 | 12 fps | Once | Leap to the right: push off, stretched in the air (2 frames), paws down, crouched on the target. The game moves the cat forward, so keep the body on column 64. |
| `cat_swat.png` | 5 | 14 fps | Once | Hits something in front with a paw: raise, swing, **contact on frame 3**, follow through, back. At contact the paw is near column 108, row 104. |
| `cat_hold_ball.png` | 4 | 6 fps | Loop | Lies on its side hugging the ball and kicking it with its back feet. **The ball is part of this drawing** and must look the same as in `ball_roll`. |
| `cat_paws_up.png` | 4 | 6 fps | Loop | Stands on its hind legs, front paws reaching and grabbing at something above |
| `cat_hop.png` | 3 | 8 fps | Once | Small jump straight up with paws raised: crouch, up, reach |

### 4.3 Batch C: reactions

| File | Frames | Speed | Plays | Description |
|---|---|---|---|---|
| `cat_look.png` | 3 | Single poses | n/a | Sitting, as in `cat_sit`, looking to the right. **Not an animation.** Frame 1: head turned **up**. Frame 2: head **level**. Frame 3: head turned **down**. Only the head changes. |
| `cat_startled.png` | 3 | 8 fps | Once | Classic scared cat: back arched, fur and tail puffed up, all four legs stiff |
| `cat_petted.png` | 4 | 6 fps | Loop | Sitting, eyes closed, blissful, head pushing upward into an invisible hand |
| `cat_confused.png` | 4 | 6 fps | Loop | Sitting, tilts its head left and right, puzzled. Also used after shrinking back to normal. |

## 5. Pot: 4 files, 11 frames

A small round magic cauldron or clay pot, slightly mysterious, that a cat would want to climb into. 128×128 frames with the base on **row 119** and the centre on **column 64**.

- Size: about 112 px wide and 84 px high.
- The opening is an ellipse seen slightly from above, about 72 px wide and 20 px high, centred on **column 64, row 40**. The inside is dark and may glow a little.

| File | Frames | Speed | Plays | Description |
|---|---|---|---|---|
| `pot_idle.png` | 1 | Still | n/a | The empty pot |
| `pot_shake.png` | 4 | 14 fps | Loop | Rattles and bulges as something moves inside. Also used as a hint when a cat is held above it. |
| `pot_peek.png` | 3 | 8 fps | Loop | The pot shakes **with the cat inside**: ears and eyes appear above the rim and disappear. Pot and cat in one drawing. |
| `pot_burst.png` | 3 | 10 fps | Once | The magic goes off: the pot squashes, bright flash from the opening, settles back. The last frame leads into `pot_idle`. |

## 6. Ball, effects and emotes: 8 files, 26 frames

| File | Frame size | Frames | Speed | Plays | Description |
|---|---|---|---|---|---|
| `ball_roll.png` | 32×32 | 4 | Follows the ball | Loop | A ball about 30 px wide that fills the frame down to the bottom row. Quarter turns while rolling to the right. A stripe or yarn threads make the turning visible. |
| `smoke.png` | 128×128 | 8 | 12 fps | Once | Magic puff of smoke, centred in the frame: starts small, swells to nearly the full frame by frame 3, breaks into wisps and disappears. It must hide a cat completely on frames 3 to 5. Blue-white in the sketch. |
| `sparkle.png` | 64×64 | 4 | 10 fps | Once | A few small stars that burst out from the centre and fade |
| `laser_dot.png` | 16×16 | 2 | 6 fps | Loop | Bright red dot about 12 px wide with a light centre, flickering slightly |
| `emote_zzz.png` | 32×32 | 2 | 2 fps | Loop | "Zzz" above a sleeping cat |
| `emote_heart.png` | 32×32 | 2 | 4 fps | Loop | Heart, beating |
| `emote_alert.png` | 32×32 | 2 | 6 fps | Loop | "!" |
| `emote_question.png` | 32×32 | 2 | 3 fps | Loop | "?" |

Emotes float above the cat's head without a speech bubble. They need a dark outline to be readable on any background.

## 7. App icon: 1 icon, 4 sizes

The cat's face, used in the taskbar tray and in Explorer. The two small sizes should be drawn separately, since a scaled-down large icon becomes unreadable.

| File | Size | Used for |
|---|---|---|
| `icon_16.png` | 16×16 | Tray. The most important one: just a face with ears. |
| `icon_32.png` | 32×32 | Tray on high-resolution screens |
| `icon_48.png` | 48×48 | Explorer |
| `icon_256.png` | 256×256 | Large preview, drawn smoothly at full size |

## 8. How to test your art in the game

1. Ask for the folder with `DesktopCat.exe`.
2. Next to the exe, create the folders `assets\sprites`.
3. Put your PNG files there, with the exact names from this list.
4. Start the game, or exit it from the tray icon and start it again.

Your files are used instead of the built-in ones. Files that you have not drawn yet keep their placeholder. If the game says that a picture is unusable, check the image size: width = frame size × number of frames.

## 9. Delivery

- `sprites/` with the 37 PNG files
- `icon/` with the 4 icon sizes
- `source/` with the layered working files, preferably Aseprite, and the palette

Suggested order, so that the style can be agreed before most of the work is done:

| Step | Content | Frames |
|---|---|---|
| 1 | The first frame of `cat_sit`, one frame each of `cat_walk_side`, `pot_idle` and `ball_roll` | Approval |
| 2 | Batch A | 57 |
| 3 | Ball, pot, and batch B | 60 |
| 4 | Batch C, effects and emotes | 36 |
| 5 | App icon | 4 sizes |

## 10. Checklist

**Batch A**

- [ ] `cat_sit.png` 768×128
- [ ] `cat_walk_side.png` 768×128
- [ ] `cat_walk_toward.png` 768×128
- [ ] `cat_walk_away.png` 768×128
- [ ] `cat_yawn.png` 768×128
- [ ] `cat_sleep.png` 512×128
- [ ] `cat_stretch.png` 768×128
- [ ] `cat_groom.png` 1024×128
- [ ] `cat_held.png` 512×128
- [ ] `cat_fall.png` 256×128
- [ ] `cat_land.png` 384×128

**Batch B**

- [ ] `cat_run_side.png` 768×128
- [ ] `cat_run_toward.png` 768×128
- [ ] `cat_run_away.png` 768×128
- [ ] `cat_notice.png` 256×128
- [ ] `cat_stalk.png` 512×128
- [ ] `cat_pounce.png` 640×128
- [ ] `cat_swat.png` 640×128
- [ ] `cat_hold_ball.png` 512×128
- [ ] `cat_paws_up.png` 512×128
- [ ] `cat_hop.png` 384×128

**Batch C**

- [ ] `cat_look.png` 384×128
- [ ] `cat_startled.png` 384×128
- [ ] `cat_petted.png` 512×128
- [ ] `cat_confused.png` 512×128

**Pot**

- [ ] `pot_idle.png` 128×128
- [ ] `pot_shake.png` 512×128
- [ ] `pot_peek.png` 384×128
- [ ] `pot_burst.png` 384×128

**Ball, effects and emotes**

- [ ] `ball_roll.png` 128×32
- [ ] `smoke.png` 1024×128
- [ ] `sparkle.png` 256×64
- [ ] `laser_dot.png` 32×16
- [ ] `emote_zzz.png` 64×32
- [ ] `emote_heart.png` 64×32
- [ ] `emote_alert.png` 64×32
- [ ] `emote_question.png` 64×32

**App icon**

- [ ] `icon_16.png`
- [ ] `icon_32.png`
- [ ] `icon_48.png`
- [ ] `icon_256.png`

## 11. Making the art with Gemini

Gemini draws large pictures and cannot deliver exact 128×128 frames, so the work has three parts: a prompt for each file, a guide picture that shows Gemini the layout, and a script that turns the result into a file the game accepts.

### 11.1 Steps

1. Create the folder `art\gemini` in the project. All pictures from Gemini go there.
2. **Make the three references** with the prompts in [11.2](#112-references-make-these-first). Try until you really like them, since every other picture copies them. Save them as `ref_cat.png`, `ref_pot.png` and `ref_ball.png`.
3. **For each file,** start a new chat, attach the pictures listed above the prompt **in that order**, and paste the prompt. The guides are in [`docs/gemini/guides`](gemini/guides).
4. Save the picture in full size under the name of the file, for example `cat_sit.png`. JPG and WebP also work.
5. **Convert** everything that is there so far (needs Python with Pillow and NumPy):

   ```powershell
   python tools\import_sprites.py art\gemini
   python tools\check_art.py build\assets\sprites   # also reports files that are still missing
   ```

6. Look at the moving previews in `build\assets\preview`, then restart `build\DesktopCat.exe`. It uses the new files at once.
7. **When you are happy,** copy `build\assets\sprites` and `build\assets\icon` over the same folders in `assets`, run `python tools\make_icon.py`, and build with `.\build.ps1`.

Start with `cat_sit` and `cat_walk_side`, convert them and look at them in the game before doing the rest.

**What the script does:** removes the green, cuts out the frames, gives them the size and position of the guide, reduces them to the real pixel size and draws a clean outline: white around the cat, dark around everything else. The cat always becomes pure black and white, even if Gemini adds a little grey or colour. The pot and the ball get the colours of their references.

**Good to know**

- **Use the best image model you have.** Lighter models are worse at following several pictures at once.
- **Choose the aspect ratio** given above each prompt, if your version of Gemini has that setting.
- **The prompts ask for smooth drawings, not for pixel art.** The script makes the pixels. Large square blocks from Gemini would only make the result rougher.
- **Avoid anything green,** because green is removed.
- **Transparent background:** the script also accepts it. If you use the Gemini API with a transparent background, replace the sentence about the green background with "The background is transparent."
- **Expect several tries.** Walking and running are the hardest. If an animation never gets smooth, a file with fewer different drawings, such as the same frame used twice, still looks better than one that jitters.
- **Optional files:** the laser dot and the four emotes are so small that the existing ones may already be good enough.

### 11.2 References: make these first

**`ref_cat`** · 1:1 · no attachment

```text
Create a character reference sheet for a cat in a 2D game.

The cat: a cute, very simple black cat, drawn like a flat paper cut-out. Purely black and white. The whole cat is one solid black shape (#000000) with smooth, rounded, bean-like curves. Large round head, small pointed ears, short legs with small round feet, and a long thin tail. The face consists only of two big round white eyes, each with a black upright oval pupil, and two long thin white whiskers on each side. Ears, paws, chest and belly are the same plain black as the rest. A clean white outline runs around the whole cat, so that it stands out on any background.

Four drawings of the same cat, from left to right, top row first:
1. Sitting, turned slightly to the right, calm face
2. Standing in side view, facing right, tail up
3. Standing, facing the viewer, yawning with closed eyes. Only in this drawing a mouth is visible: a small, plain white oval. The closed eyes are thin white curves
4. Standing, seen from behind, tail up

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Clear, charming silhouette. The only two colours in the drawings are black and white. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`ref_pot`** · 1:1 · no attachment

```text
Create a sprite for a 2D game.

A small, round, slightly mysterious magic cauldron that a cat would want to climb into. Wide body in deep purple, a turquoise rim and a turquoise band with small cream stars, short stubby feet. The opening is a wide oval seen slightly from above, dark inside with a faint turquoise glow. The pot is empty. It is about one third wider than it is high.

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. At most 12 colours. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, one single drawing in the middle, filling about three quarters of the width. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`ref_ball`** · 1:1 · no attachment

```text
Create a sprite for a 2D game.

A round ball of blue yarn, a cat toy. A few thick light blue and dark blue threads cross its surface, so that turning is clearly visible.

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. At most 5 colours. Very simple shapes that stay readable at this tiny size.
Canvas: 1:1, one single drawing in the middle, filling about three quarters of the width. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.3 Batch A: the basics

`cat_sleep` comes before `cat_yawn` here, because the yawn has to end in the sleeping pose.

**`cat_sit`** · 3:2 · attach `ref_cat` + [`guides/cat_sit.png`](gemini/guides/cat_sit.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat sits calmly, turned slightly to the right. A quiet loop: the body and head stay exactly the same in all frames, and only the tail tip and the eyes change.

The 6 drawings, from left to right, top row first:
1. Eyes open, tail tip resting on the ground beside the body
2. Tail tip lifted a little
3. Tail tip curled up
4. Tail tip lifted a little
5. Eyes closed in a blink, tail tip on the ground
6. Same as frame 1

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_walk_side`** · 3:2 · attach `ref_cat` + [`guides/cat_walk_side.png`](gemini/guides/cat_walk_side.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat walks to the right in side view, relaxed, tail up. A loop in place: the body stays in the middle of each cell and only bobs up and down slightly.

The 6 drawings, from left to right, top row first:
1. Front right and back left legs reach forward, the other two back
2. Weight moves onto the forward legs, body slightly lower
3. Legs pass under the body, body at its highest
4. Front left and back right legs reach forward, the other two back
5. Weight moves onto the forward legs, body slightly lower
6. Legs pass under the body, body at its highest

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_walk_toward`** · 3:2 · attach `ref_cat` + [`guides/cat_walk_toward.png`](gemini/guides/cat_walk_toward.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat walks straight toward the viewer. Face, chest and front paws are visible, tail up behind the head. A loop in place.

The 6 drawings, from left to right, top row first:
1. Left front paw forward and lower, right front paw back
2. Weight on the left paw, body slightly lower
3. Paws level, body at its highest
4. Right front paw forward and lower, left front paw back
5. Weight on the right paw, body slightly lower
6. Paws level, body at its highest

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_walk_away`** · 3:2 · attach `ref_cat` + [`guides/cat_walk_away.png`](gemini/guides/cat_walk_away.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat walks straight away from the viewer. The back of the head, the back and the raised tail are visible, and the face is hidden. A loop in place.

The 6 drawings, from left to right, top row first:
1. Left back paw forward, right back paw behind, tail leaning left
2. Weight on the left paw, body slightly lower
3. Paws level, body at its highest, tail upright
4. Right back paw forward, left back paw behind, tail leaning right
5. Weight on the right paw, body slightly lower
6. Paws level, body at its highest, tail upright

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_sleep`** · 1:1 · attach `ref_cat` + [`guides/cat_sleep.png`](gemini/guides/cat_sleep.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat sleeps, curled into a round ball with the tail around its body, head on its paws and eyes closed. A very calm breathing loop: the outline changes only very slightly.

The 4 drawings, from left to right, top row first:
1. Breathed out, back at its lowest
2. Breathing in, back slightly higher
3. Breathed in, back at its highest
4. Breathing out, back slightly lower

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_yawn`** · 3:2 · attach `ref_cat` + [`guides/cat_yawn.png`](gemini/guides/cat_yawn.png) + `cat_sleep`

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.
Image 3 is the finished sleeping animation of the same cat.

Animation: The cat yawns and goes to sleep. It plays once.

The 6 drawings, from left to right, top row first:
1. Sits with sleepy, half-closed eyes
2. Head tilts back, mouth starts to open
3. Biggest yawn: mouth wide open, eyes squeezed shut
4. Mouth closed, front body sinks down
5. Lies down and starts to curl up, eyes closed
6. Curled into a ball, exactly like the first drawing in image 3

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. The open mouth is a small, plain white oval, and it disappears completely when closed. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_stretch`** · 3:2 · attach `ref_cat` + [`guides/cat_stretch.png`](gemini/guides/cat_stretch.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat has just woken up and stretches, facing right. It plays once.

The 6 drawings, from left to right, top row first:
1. Lies curled up, head raised, sleepy eyes
2. Gets up on all four legs, back low
3. Front paws slide forward, chest lowers
4. Deepest stretch: chest near the ground, back end high, eyes closed, happy
5. Rises again, back slightly arched
6. Stands relaxed on all four legs, eyes open

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_groom`** · 16:9 · attach `ref_cat` + [`guides/cat_groom.png`](gemini/guides/cat_groom.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat sits and washes itself. A loop: the lower body and tail stay the same, and only the head and one front paw move.

The 8 drawings, from left to right, top row first:
1. Sits and lifts one front paw
2. Paw in front of the mouth
3. Licks the paw, head bent over it, eyes closed
4. Licks the paw again, head slightly lower
5. Paw moves up beside the head
6. Paw wipes over the ear, head tilted toward it
7. Paw wipes down over the cheek, eyes closed
8. Paw moves back down to the start

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 16:9, 4 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_held`** · 1:1 · attach `ref_cat` + [`guides/cat_held.png`](gemini/guides/cat_held.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat is lifted by the fur in the middle of its back, by an invisible hand. The back is the highest point and the body hangs from it in an upside-down U: head and front legs dangle on the right, back legs and tail dangle on the left. Its face looks resigned. A gentle swinging loop: the highest point of the back stays at the same place in every cell.

The 4 drawings, from left to right, top row first:
1. Legs and tail hang straight down
2. Legs and tail swing slightly to the left
3. Legs and tail hang straight down, eyes half closed
4. Legs and tail swing slightly to the right

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_fall`** · 3:2 · attach `ref_cat` + [`guides/cat_fall.png`](gemini/guides/cat_fall.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat falls through the air, belly down. All four legs are spread, the tail points up and the eyes are wide open. A fast loop.

The 2 drawings, from left to right:
1. Legs spread wide, tail bent to the left
2. Legs a little higher, tail bent to the right

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_land`** · 21:9 · attach `ref_cat` + [`guides/cat_land.png`](gemini/guides/cat_land.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat has just landed on its feet, facing right. It plays once.

The 3 drawings, from left to right:
1. Squashed flat by the impact, legs bent, body wide and low, eyes shut
2. Half risen, legs still bent
3. Stands normally on all four legs, eyes open

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.4 Batch B: playing

**`cat_run_side`** · 3:2 · attach `ref_cat` + [`guides/cat_run_side.png`](gemini/guides/cat_run_side.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat gallops to the right in side view at full speed, tail streaming behind. A loop in place: the body stays in the middle of each cell.

The 6 drawings, from left to right, top row first:
1. Back legs push off, front legs reach forward
2. Fully stretched in the air, front legs far forward, back legs far back
3. Front paws touch the ground, back starts to round
4. Front legs under the body, back legs swing forward
5. Fully gathered in the air, back rounded, all four paws close together under the belly
6. Back paws touch the ground ahead of the front paws

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_run_toward`** · 3:2 · attach `ref_cat` + [`guides/cat_run_toward.png`](gemini/guides/cat_run_toward.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat gallops straight toward the viewer. Face and front paws are visible, ears laid back slightly. A loop in place.

The 6 drawings, from left to right, top row first:
1. Both front paws reach forward and up
2. Stretched in the air, body at its highest
3. Front paws touch the ground, head lower
4. Body gathered and low, back paws visible beside the front paws
5. Back paws push off, body rises
6. Front paws lift again

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_run_away`** · 3:2 · attach `ref_cat` + [`guides/cat_run_away.png`](gemini/guides/cat_run_away.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat gallops straight away from the viewer. The back of the head, the back and the tail are visible, and the face is hidden. A loop in place.

The 6 drawings, from left to right, top row first:
1. Both back paws push off, soles visible
2. Stretched in the air, body at its highest, tail straight
3. Front paws touch the ground, back end high
4. Body gathered and low, back paws close together
5. Back paws touch the ground, tail swings
6. Body rises for the next push

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_notice`** · 3:2 · attach `ref_cat` + [`guides/cat_notice.png`](gemini/guides/cat_notice.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat stands facing right and suddenly notices something. It plays once.

The 2 drawings, from left to right:
1. Stands relaxed, head just starting to rise
2. Fully alert: head high, ears straight up, eyes very wide, tail stiff

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_stalk`** · 1:1 · attach `ref_cat` + [`guides/cat_stalk.png`](gemini/guides/cat_stalk.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat is about to pounce. It crouches very low facing right, chest near the ground, eyes fixed ahead with wide pupils. A loop in which only the raised back end and the tail wiggle.

The 4 drawings, from left to right, top row first:
1. Back end in the middle, tail low
2. Back end shifted slightly left, tail tip right
3. Back end in the middle, tail raised
4. Back end shifted slightly right, tail tip left

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_pounce`** · 3:2 · attach `ref_cat` + [`guides/cat_pounce.png`](gemini/guides/cat_pounce.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat leaps to the right onto a target, in side view. It plays once. The body stays in the middle of each cell, because the game moves it.

The 5 drawings, from left to right, top row first:
1. Pushes off: back legs extended on the ground, front body rising
2. In the air, fully stretched, front paws reaching forward
3. In the air, highest point, front paws starting to point down
4. Front paws land first, back end still high
5. Crouched low over the target, both front paws pressed on the ground

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The sixth cell, bottom right, stays empty green. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_swat`** · 3:2 · attach `ref_cat` + [`guides/cat_swat.png`](gemini/guides/cat_swat.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat hits something on the ground in front of it with one front paw, facing right. It plays once. The other three paws stay in place.

The 5 drawings, from left to right, top row first:
1. Front paw raised beside the head, eyes on the target
2. Paw swings forward and down
3. Contact: leg fully extended to the right, paw just above the ground
4. Paw follows through to the side
5. Paw back on the ground, standing

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 3:2, 3 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The sixth cell, bottom right, stays empty green. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_hold_ball`** · 1:1 · attach `ref_cat` + `ref_ball` + [`guides/cat_hold_ball.png`](gemini/guides/cat_hold_ball.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is the reference for the ball. Draw exactly this ball: same colours, proportions and line style.
Image 3 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat and the ball from the references. Where a pose differs from the list below, follow the list.

Animation: The cat lies on its side, hugs a ball with its front paws and kicks it with its back feet, playful and happy. A loop: the ball stays at the same place and the same size in all frames.

The 4 drawings, from left to right, top row first:
1. Hugs the ball, back legs pulled in
2. Back legs kick against the ball, eyes squeezed shut
3. Presses its face against the ball, back legs pulled in
4. Back legs kick against the ball

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the cat and a thin dark outline around the ball. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_paws_up`** · 1:1 · attach `ref_cat` + [`guides/cat_paws_up.png`](gemini/guides/cat_paws_up.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat stands upright on its hind legs, facing the viewer and turned slightly right. It looks up and grabs at something above its head. A loop: the hind paws stay in place.

The 4 drawings, from left to right, top row first:
1. Both front paws raised beside the head
2. Left front paw stretched high
3. Both front paws raised, clapping together above the head
4. Right front paw stretched high

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_hop`** · 21:9 · attach `ref_cat` + [`guides/cat_hop.png`](gemini/guides/cat_hop.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat makes a small jump straight up to grab something above. It plays once.

The 3 drawings, from left to right:
1. Crouches low, looking up
2. Jumps: hind legs stretched below, front paws rising
3. Highest point: both front paws reaching up, hind paws clearly above the ground line of frame 1

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.5 Batch C: reactions

**`cat_look`** · 21:9 · attach `ref_cat` + [`guides/cat_look.png`](gemini/guides/cat_look.png) + `cat_sit`

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.
Image 3 is the finished sitting animation of the same cat.

Three separate poses, not an animation. The cat sits exactly as in the first drawing of image 3. Body, legs and tail are identical in all three, and only the head changes.

The 3 drawings, from left to right:
1. Head turned right and up, looking up
2. Head turned right, level, looking straight to the right
3. Head turned right and down, looking at the ground

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_startled`** · 21:9 · attach `ref_cat` + [`guides/cat_startled.png`](gemini/guides/cat_startled.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat gets a big fright, like the classic scared cat. It faces right and plays once.

The 3 drawings, from left to right:
1. Flinches: eyes wide, ears back, legs stiff
2. Back arched high, fur starting to stand up, tail rising
3. Back fully arched, fur spiky, tail straight up and puffed to double thickness, standing on the tips of its paws

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_petted`** · 1:1 · attach `ref_cat` + [`guides/cat_petted.png`](gemini/guides/cat_petted.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat sits and enjoys being petted by an invisible hand. Its eyes are closed in happy, upward-curved lines. A gentle loop.

The 4 drawings, from left to right, top row first:
1. Head level, ears relaxed
2. Head pushes up into the hand, ears flattened sideways
3. Head pushed up and tilted slightly right
4. Head sinks back slightly

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`cat_confused`** · 1:1 · attach `ref_cat` + [`guides/cat_confused.png`](gemini/guides/cat_confused.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the cat from the reference. Where a pose differs from the list below, follow the list.

Animation: The cat sits and does not understand what happened. The eyes are wide open. A loop: the body stays the same and only the head tilts.

The 4 drawings, from left to right, top row first:
1. Head upright, one ear lowered
2. Head tilted clearly to the left
3. Head upright, blinking
4. Head tilted clearly to the right

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.6 Pot

**`pot_idle`** · 1:1 · attach `ref_pot` + [`guides/pot_idle.png`](gemini/guides/pot_idle.png)

```text
Create a sprite for a 2D game.

Image 1 is the reference for the pot. Draw exactly this pot: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the pot from the reference. Where a pose differs from the list below, follow the list.

The empty pot stands still. One single drawing, centred.

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, one drawing in the middle. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`pot_shake`** · 1:1 · attach `ref_pot` + [`guides/pot_shake.png`](gemini/guides/pot_shake.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the pot. Draw exactly this pot: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the pot from the reference. Where a pose differs from the list below, follow the list.

Animation: The pot rattles because something moves inside it. A fast loop: the pot stays at its place and never opens further.

The 4 drawings, from left to right, top row first:
1. Leans slightly left, right foot lifted
2. Bulges wider and a little lower
3. Leans slightly right, left foot lifted
4. Stretched slightly taller and narrower

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`pot_peek`** · 21:9 · attach `ref_pot` + `ref_cat` + [`guides/pot_peek.png`](gemini/guides/pot_peek.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the pot. Draw exactly this pot: same colours, proportions and line style.
Image 2 is the reference for the cat. Draw exactly this cat: same colours, proportions and line style.
Image 3 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the pot and the cat from the references. Where a pose differs from the list below, follow the list.

Animation: The cat hides inside the shaking pot and peeks out over the rim. Only the parts above the rim are visible. A loop.

The 3 drawings, from left to right:
1. Only the tips of both ears above the rim, pot leaning slightly left
2. Ears and wide eyes above the rim, front paws holding the rim, pot upright
3. Ears and the top of the eyes above the rim, pot leaning slightly right

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the cat and a thin dark outline around the pot. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. Legs and tail stand clear of the body, so that the silhouette alone shows the pose. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`pot_burst`** · 21:9 · attach `ref_pot` + [`guides/pot_burst.png`](gemini/guides/pot_burst.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the pot. Draw exactly this pot: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the pot from the reference. Where a pose differs from the list below, follow the list.

Animation: The magic in the pot goes off. It plays once.

The 3 drawings, from left to right:
1. The pot is squashed wide and low, light gathering in the opening
2. The pot is stretched tall, and a bright white and yellow star-shaped flash shoots from the opening
3. Almost back to its normal shape, a few small yellow sparks above the opening

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Seen from the front and slightly above, about 30 degrees, like a classic top-down adventure game.
Canvas: 21:9, 3 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.7 Ball, effects and emotes

**`ball_roll`** · 1:1 · attach `ref_ball` + [`guides/ball_roll.png`](gemini/guides/ball_roll.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is the reference for the ball. Draw exactly this ball: same colours, proportions and line style.
Image 2 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with the ball from the reference. Where a pose differs from the list below, follow the list.

Animation: The ball rolls to the right. A loop of quarter turns: outline, size and light stay the same, and only the pattern turns clockwise.

The 4 drawings, from left to right, top row first:
1. Pattern as in image 1
2. Pattern turned 90 degrees clockwise
3. Pattern turned 180 degrees
4. Pattern turned 270 degrees clockwise

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Very simple shapes that stay readable at this tiny size.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`smoke`** · 16:9 · attach [`guides/smoke.png`](gemini/guides/smoke.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: A magic puff of smoke in white and pale blue, made of round, cartoon-like clouds with a slightly darker blue edge. Fully solid, without see-through parts. It plays once, and every drawing is centred in its cell.

The 8 drawings, from left to right, top row first:
1. Small tight puff, about a quarter of the cell wide
2. Growing quickly, about two thirds of the cell
3. Full size, one dense round cloud without gaps
4. Still full size and dense, clouds billowing
5. Still full size and dense, edge starting to loosen
6. Breaks up into several separate clouds with gaps
7. A few small wisps, drifting outward
8. Only three or four tiny wisps left

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a slightly darker edge in the same colour.
Canvas: 16:9, 4 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`sparkle`** · 1:1 · attach [`guides/sparkle.png`](gemini/guides/sparkle.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: Small golden stars burst out from the centre and fade. It plays once.

The 4 drawings, from left to right, top row first:
1. Tight cluster of bright stars in the centre
2. Five four-pointed stars spreading outward in a ring
3. Stars further out and smaller
4. Only a few tiny stars left, far apart

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a slightly darker edge in the same colour.
Canvas: 1:1, 2 columns × 2 rows, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`laser_dot`** · 3:2 · attach [`guides/laser_dot.png`](gemini/guides/laser_dot.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: A glowing red laser dot, seen as a simple round dot. A flickering loop.

The 2 drawings, from left to right:
1. Bright red dot with a small white centre
2. Same dot, slightly darker, pink centre

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a slightly darker edge in the same colour. Very simple shapes that stay readable at this tiny size.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`emote_zzz`** · 3:2 · attach [`guides/emote_zzz.png`](gemini/guides/emote_zzz.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: The letters "Zz" for a sleeping cartoon character, light blue, a small Z and a larger Z rising to the right. A slow loop.

The 2 drawings, from left to right:
1. Both letters low
2. Both letters slightly higher, the upper one smaller

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Very simple shapes that stay readable at this tiny size.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`emote_heart`** · 3:2 · attach [`guides/emote_heart.png`](gemini/guides/emote_heart.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: A red cartoon heart with a small white highlight. A beating loop.

The 2 drawings, from left to right:
1. Heart at full size
2. Same heart, slightly smaller

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Very simple shapes that stay readable at this tiny size.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`emote_alert`** · 3:2 · attach [`guides/emote_alert.png`](gemini/guides/emote_alert.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: A bold yellow exclamation mark. A bouncing loop.

The 2 drawings, from left to right:
1. Exclamation mark at full height
2. Same mark, slightly squashed

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Very simple shapes that stay readable at this tiny size.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`emote_question`** · 3:2 · attach [`guides/emote_question.png`](gemini/guides/emote_question.png)

```text
Create a sprite sheet for a 2D game.

Image 1 is a rough layout guide. Keep its grid, number of drawings, drawing size, positions and facing direction, and replace the rough drawings with clean, polished ones. Where a pose differs from the list below, follow the list.

Animation: A bold light blue question mark. A swaying loop.

The 2 drawings, from left to right:
1. Question mark tilted slightly left
2. Question mark tilted slightly right

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, dark outline around the whole silhouette. Very simple shapes that stay readable at this tiny size.
Canvas: 3:2, 2 columns × 1 row, one drawing in the middle of each cell, all at the same scale, with wide empty gaps between them. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.8 App icon

Two pictures give all four icon files: `icon_large` becomes 32, 48 and 256 pixels, and `icon_small` becomes 16 pixels.

**`icon_large`** · 1:1 · attach `ref_cat`

```text
Create an app icon.

Image 1 is the reference for the cat. Draw exactly this cat: same colours and line style.

Only the cat's head, seen from the front, with both ears complete, big open eyes and whiskers. No body and no neck.

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside. The face shows only the eyes and whiskers, in pure white (#FFFFFF): big round white eyes with a black upright oval pupil, and two thin white whiskers on each side, as thick as the outline. Closed eyes are thin white curves.
Canvas: 1:1, one single drawing in the middle, filling about three quarters of the canvas. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

**`icon_small`** · 1:1 · attach `ref_cat`

```text
Create an app icon.

Image 1 is the reference for the cat. Draw exactly this cat: same colours and line style.

Only the cat's head, seen from the front, strongly simplified for a tiny tray icon: a simple black head shape with two large ears and two large white dots with a black centre as eyes. Nothing else in the face. Only black and white.

Style: flat 2D cartoon with smooth, clean curves and crisp edges, solid colours without shading or gradients, and a thin, even, clean white outline around the whole silhouette. The cat is purely black and white: one flat, solid black (#000000) silhouette with smooth, rounded shapes and an empty, plain black inside.
Canvas: 1:1, one single drawing in the middle, filling about three quarters of the canvas. The whole background is one flat, evenly lit pure green (#00FF00), also directly below and around the drawings. Green appears nowhere else. The picture contains only the drawings on green, without shadows, text, numbers, frames or grid lines.
```

### 11.9 If the result is not right

Answer in the same chat. Change one thing at a time.

| Problem | Follow-up prompt |
|---|---|
| One bad drawing | `Change only drawing 4: the front paw must touch the ground. Keep everything else exactly the same.` |
| Wrong number of drawings | `Draw exactly 6 drawings in 3 columns and 2 rows, placed as in the layout guide.` |
| The cat looks different | `The cat must match image 1 exactly: same head size, same round white eyes and same outline. Keep the poses.` |
| The cat gets grey lines, shading, stripes or fur texture | `Make the cat purely black and white: one flat solid black, without grey, shading or texture. Keep the white eyes, the whiskers and the white outline.` |
| The white outline is missing, thick or glowing | `Give the cat one thin, even white outline with crisp edges and no glow. Keep everything else the same.` |
| A nose, mouth, pink ears or paw pads appear | `Make the face completely plain: only the two white eyes and the whiskers on solid black. Ears and paws are solid black too.` |
| Whiskers break up or flicker in the game | `Draw exactly two straight white whiskers on each side, as thick as the outline, with the same length and position on the head in every drawing.` If it stays bad, ask for a cat without whiskers. |
| Legs or tail vanish in the black body | `Move the legs and tail away from the body so that green shows between them. The outline alone must show the pose.` |
| The size changes between drawings | `Draw the cat at the same scale in every cell, with the feet at the same height as in the layout guide.` |
| Drawings touch or are cut off | `Make all drawings 15% smaller and leave a wide empty gap around each one.` |
| Soft or blurry look | `Redraw this with crisp, clean edges and flat solid colours, without blur or gradients.` |
| Blocky, jagged edges | `Redraw this with smooth, clean curves instead of square pixels. Keep the poses.` |
| Shadow, or an uneven background | `Make the whole background one flat pure green #00FF00, also under the feet. Keep the drawings exactly the same.` |

| Message from the script | What to do |
|---|---|
| `the background is neither flat green nor transparent` | Use the background prompt above |
| `frames touch each other` | Use the prompt for drawings that touch |
| `more than 5 frames drawn` | Fine if the extra one is last, otherwise use the prompt for the wrong number |
| `frame 3 is empty` | A drawing is missing or in the wrong cell |
| `no ref_pot picture` | Put the reference into the same folder |

If a sprite comes out too small or too large next to the others, convert it again with another size: `python tools\import_sprites.py art\gemini --only cat_run_side --size 1.1`
