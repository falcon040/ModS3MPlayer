# Compact List (1.4.1)

Base: 1.4.1 with playlist folder/ZIP restoration and FFT long-run fix.

The right-side, headerless playlist remains exactly the height of the player. Replace the former fixed 22-pixel rows, 9-pixel vertical padding and 13.5-pixel font with scale-appropriate physical-pixel geometry:

| Main scale | Main height | Row height | Verdana font | Visible rows before | After |
|---|---:|---:|---:|---:|---:|
| 50% | 120 px | 15 px | 11 px | 4 | 7 |
| 70% | 168 px | 17 px | 12.5 px | 6 | 9 |
| 100% | 240 px | 20 px | 13.5 px | 10 | 11 |

- Balance leftover vertical space above/below the complete rows (minimum 6 pixels at supported heights). Keep original filenames including extensions, fixed aligned number and filename columns, theme and selection/hover colors, content-based width and monitor fit.
- The shared portable model supplies typography, row origins, visible rows, scroll bounds, and mouse hit testing. The highlight and clickable area use the same inset and row bounds. Empty rows and outer margins are non-clickable.
- GDI+ measures visible filename ink with the exact selected compact font; the width cache includes height, not just visible row count. Center text vertically and preserve ellipsis fallback when a name cannot fit on screen.
- On a scale change, preserve the current track in view if it was previously visible; deliberate browsing away from the active track remains undisturbed. Wheel steps (3 normal / 30 right-button fast), active selection, single click playback, no scrollbar/header/search and the right-side docking policy are unchanged.
- The main player, instrument popup font/metrics, config persistence, decoder and audio code remain unchanged.

## High Contrast White follow-up

Only playlist text ink changed: fixed opaque white RGB (255,255,255) for all filenames, index RGB (225,231,239), selected index RGB (240,244,250). These ink colors bypass the palette tint so file names remain white in every theme; the existing background/selection/hover color, Verdana regular sizes, antialiasing, width calculation and layered-window global opacity remain unchanged. Other panels and the main player are untouched.

The portable regression checks nominal solid-pixel contrast against the existing theme-gradient endpoints and hover/selection blends. The minimum nominal ratios are approximately 4.03:1 for filename ink and 3.65:1 for number ink, before layered opacity and antialiasing. Some existing highlight/theme combinations cannot reach 4.5:1 with white alone; this is not a contrast certification for the rendered transparent GUI. Native Windows visual validation remains outstanding.

## Tests

Portable C++17 playlist regression: all pixels in each row at the three scales map to the correct index, margins/unused rows reject clicks, scroll/clamp/resize behavior up to 5,000 entries, existing column alignment and content width tests; passed with `-Wall -Wextra -Werror`. The real native GDI+ font rendering/Windows GUI and Visual Studio build remain to be verified.
