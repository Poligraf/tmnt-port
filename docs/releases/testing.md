TMNT testing: the next release's changes, for the players to try before it comes out. It is not a release: it is
made again at each change, and something in it may not work yet. Tell what you find in the issues
(github.com/cheviman/tmnt-port/issues), with the version TMNT's OPTIONS shows at the bottom right (V...-TEST...).
As in a release, nothing of the game comes in these packages: keep your own `tmnt.zip` (MAME's ROM set, World 4
Players) beside the game, and it takes its assets out of it the first time it starts.

**To try**

- **RecompLauncher**: each computer's package carries `recomplauncher.json`, so
  [RecompLauncher](https://recomplauncher.com/game/tmnt-port) can set TMNT up for you: you pick your `tmnt.zip` once, and
  it keeps the game's assets, settings and saves in the game's folder; its Big Picture mode starts the games in full
  screen. If you use it, say how it went.
- **The packages' new names**, so a launcher can tell what each is for: `tmnt-arcade-macos.zip`,
  `tmnt-switch-arm64.zip`, `tmnt-android-arm64-armv7.zip`, `tmnt-anbernic-arm64.zip` and `tmnt-ios-arm64.zip`.
- **Linux**: the games are built on Debian 12, so they run on older distributions too (from glibc 2.34 on).
- **`portable.txt`** on Linux and macOS: a file of that name beside the games keeps their assets, settings and logs
  beside them, as on Windows.

The game is free, and stays free. To support the decompilations and the ports, and have a say in what comes
next: [patreon.com/ChevimanPorts](https://www.patreon.com/ChevimanPorts). Entirely optional.

Teenage Mutant Ninja Turtles is a trademark of its owner, and the arcade game is Konami's; this project is not
affiliated with or endorsed by either, nor by Nintendo, Google, Apple, Anbernic or Raspberry Pi.
