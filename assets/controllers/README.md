# Controller drawings

Each file here is a line drawing of one controller that joyscan renders with
[nanosvg](https://github.com/memononen/nanosvg) and animates by shape id.
joyscan owns the colours, line weight and highlight styling. A drawing only
supplies geometry and names, so every drawing looks the same in the app.

A drawing must meet every rule below. `dualsense.svg` is the reference.

## Which drawing is used

joyscan picks a drawing from the pad's hardware type (`SDL_GetRealGamepadType`).
DualSense and DualSense Edge pads (`SDL_GAMEPAD_TYPE_PS5`) use `dualsense.svg`.
Every other pad, and the no-controller screen, use `generic.svg`.

To add a drawing:

1. Add the file here.
2. List its generated `<name>_svg.inc` as a prerequisite of `main.o` in the
   `Makefile`.
3. Add it to `CtrlDrawingKind` and `CTRL_SVGS` in `src/controller.h`, then map
   its gamepad types to it in `ctrl_drawing()`.

Every drawing is checked at startup, so a missing required id stops joyscan.
The error names the file.

## File

- One `<svg>` per file, named after the controller: `dualsense.svg`,
  `xbox-series.svg`.
- `viewBox` starts at `0 0`. `width` and `height` are unitless and equal the
  viewBox size. joyscan takes the drawing's aspect ratio from them.
- Nothing is drawn outside the viewBox, strokes included. Leave a margin of at
  least 3 units.
- The controller body is 600 to 650 units wide. joyscan sets highlight strokes
  in drawing units, so drawings at other scales come out with heavier or
  lighter lines.

## Allowed SVG

Use only `<g>`, `<path>`, `<circle>`, `<ellipse>`, `<rect>`, `<line>`,
`<polyline>` and `<polygon>`, with presentation attributes and `transform`.

Not allowed: `<style>` blocks and CSS classes, `<use>`, `<defs>`, `<symbol>`,
`<text>`, `<image>`, gradients, patterns, masks, clip paths, filters,
`opacity` and `stroke-dasharray`. nanosvg ignores or partly supports these,
so the drawing would look different in the app than in an editor.

## Colour and line weight

- Draw all line art as strokes with `stroke-width="3"`, round caps and joins.
  joyscan recolours every stroke to its outline colour.
- Fills are not recoloured. Leave every shape unfilled (`fill="none"`).
  joyscan fills `LightBar` itself.
- For solid dots, draw a stroked circle whose radius is half the dot's radius,
  with a stroke as wide as the dot's radius.
- Leave at least 6 units between parallel lines, or they merge once
  rendered at the app's size.

## Ids

joyscan finds shapes by `id`. It is case sensitive. A missing required id stops
joyscan at startup.

- Put each id on the shape element itself, not on a `<g>`. nanosvg gives
  every shape inside a group that group's id, so a named group either
  hides its children from lookup or shadows a real id.
- A shape without an id takes the id of the nearest enclosing `<g>`. Name groups
  something that is not in the tables below, such as the controller name.
- Ids are unique.

### Required

| id | Shape | SDL input |
| --- | --- | --- |
| `Outline` | Body silhouette, closed, filled with the background | — |
| `DUp` `DRight` `DDown` `DLeft` | D-pad directions | `DPAD_UP` `DPAD_RIGHT` `DPAD_DOWN` `DPAD_LEFT` |
| `BTop` `BRight` `BBottom` `BLeft` | Face buttons by position | `NORTH` `EAST` `SOUTH` `WEST` |
| `LMeta` | Left centre button (Create, View, Select, −) | `BACK` |
| `RMeta` | Right centre button (Options, Menu, Start, +) | `START` |
| `Home` | Home or logo button | `GUIDE` |
| `L1` `R1` | Shoulder buttons | `LEFT_SHOULDER` `RIGHT_SHOULDER` |
| `L2` `R2` | Triggers, filled by how far they are pulled | left and right trigger axes |
| `LStickOutline` `RStickOutline` | Stick wells | — |
| `LeftStick` `RightStick` | Stick caps, moved with the stick | stick axes |
| `LStickDot` `RStickDot` | Stick-click marks, shown while clicked | `LEFT_STICK` `RIGHT_STICK` |

### Optional

Add these when the controller has the input.

| id | Shape | SDL input |
| --- | --- | --- |
| `Touchpad` | Touchpad surface. joyscan draws finger positions inside it, so a controller with a touchpad needs it | `TOUCHPAD`, finger positions |
| `Misc1` | Mute, Share or Capture button | `MISC1` |
| `LPaddle1` `RPaddle1` `LPaddle2` `RPaddle2` | Back paddles | `LEFT_PADDLE1` `RIGHT_PADDLE1` `LEFT_PADDLE2` `RIGHT_PADDLE2` |
| `LightBar` | Light bar area, closed, with `stroke="none"`. joyscan fills it with the light's current colour | RGB LED |
| `PlayerLED1` … `PlayerLED5` | Player LEDs, left to right, as short strokes. joyscan draws lit ones in white | player LEDs |

## Pressable shapes

Every id in the tables except `LStickOutline` and `RStickOutline` is
pressable. joyscan outlines a pressable shape in white, at the stroke width
the drawing gives it, and fills it when pressed.

- Pressable shapes are closed paths or closed basic shapes. An open path gets
  filled with a straight closing edge.
- A button's symbol (△, ✕, arrows) is a separate unnamed shape drawn after the
  button, so it stays visible on the filled button.
- The symbol sits fully inside its button.
- A button that is a logo, like the PlayStation button, is the logo outline
  itself, with no ring around it. Give it `stroke-width="1.2"` so the outline
  does not fill in the logo's gaps, and `fill-rule="evenodd"` if it has
  cutouts. See `Home` in `dualsense.svg`.

## Sticks

For each side, the well, cap and dot are `<circle>` elements that share
exactly the same `cx` and `cy`. Their radii decrease in that order.

joyscan moves the cap and dot by up to the well radius minus the cap radius,
so leave at least 6 units between the well and the cap.

## Draw order

Shapes are drawn in document order.

1. `Outline` comes first, because its background fill covers anything
   drawn before it.
2. Decorative detail and pressable shapes follow, each symbol after its
   button.
3. Within a stick, the order is well, cap, dot.

## Checking a drawing

Before adding a drawing, render it with nanosvg rather than a browser or editor,
and look at it both idle and with every pressable shape filled. Browsers
render things nanosvg does not, so a drawing that looks right in a browser
can still be wrong in joyscan.
