# Ocean Pulse

A Pebble watchface that displays the time as if it were written in wet sand on
a beach. Every minute, a wave rolls in from the horizon to wash away the old
time, then recedes to reveal the new time freshly carved into the sand.

## Features

- Sandy beach scene with sky, sun, horizon water, and textured sand
- Time digits rendered as grooves carved into the sand
- Wave animation each minute: sweeps down from the horizon, recedes, then the
  new time grows in row by row on the clean wet sand
- Color only — targets Basalt, Chalk, Diorite, and Emery (Pebble Time family)

## Building & running

```sh
pebble build                          # build for all target platforms
pebble install --emulator emery       # run on the Emery (Pebble Time 2) emulator
pebble install --emulator basalt      # run on the Basalt (Pebble Time) emulator
pebble install --phone <ip>           # install to a paired phone
```

## Target platforms

This watchface targets the four color Pebble platforms:

| Platform | Watch              | Display    |
|----------|--------------------|------------|
| basalt   | Pebble Time        | 144×168    |
| chalk    | Pebble Time Round  | 180×180 ⬤  |
| emery    | Pebble Time 2      | 200×228    |
| gabbro   | Pebble Time Round 2| 180×180 ⬤  |

Black-and-white platforms (aplite, diorite, flint) are excluded because the
design relies on color.

## Project layout

```
src/c/ocean-pulse.c   Watchface source
package.json          Project metadata (UUID, platforms, display name)
wscript               Build rules
```

## Documentation

Full SDK docs and API reference: <https://developer.repebble.com>
