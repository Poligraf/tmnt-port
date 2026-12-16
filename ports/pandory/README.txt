TMNT for the Pandory DX (from TMNT port 1.1.4, github.com/cheviman/tmnt-port)

Two games:
  tmnt         TMNT, the console version: its own menus, no coins, Splinter Way's modes.
  tmnt_arcade  TMNT Arcade, the 1989 arcade game as it was.

WHAT YOU ADD
  MAME's tmnt.zip (tmnt set, World 4 Players) in <card>/pandory/tmnt/
  The first start takes the game's assets out of it (some seconds: do not switch off).

BUTTONS                 Player 1        Player 2
  Move                  arrows          PageUp PageDown Home End
  Attack / choose       A               K
  Jump / back           B               L
  Special (both)        C               M
  Start                 1               2
  Select                I               9
  Buttons D E F and N O P do nothing.

TMNT
  Start brings a turtle in; Start or Select while playing pauses.
  Leave: pause > QUIT GAME, then EXIT in the title menu.
  After backing out to the title menu, wait for the logo: the first press only skips its animation.
  Select is never needed.

TMNT ARCADE
  Start or Select puts in a coin; then Attack plays.
  Leave: HOLD 1 AND 2 TOGETHER FOR 2 SECONDS.
  F2 (keyboard) is the service key.

PICTURE
  Whole-number size: 640x480 shows 2x. In the launcher, TMNT_SCALE=fit or stretch changes it.

VOLUME
  TMNT starts at 4 of OPTIONS > VOLUME's 0-10. TMNT Arcade is fixed at 4.

LOGS AND SWITCHES (in the launchers, roms_pandory/scripts/)
  tmnt.log / tmnt_arcade.log in the game folder. An empty file named nolog there stops them.
  TMNT_FRAMESKIP=0  never skip a picture
  TMNT_PROFILE=0    no frame timing lines

FILES THE GAMES MAKE
  assets/, tmnt.ini, controls.ini. If the buttons behave oddly after an older version,
  delete tmnt.ini and controls.ini.

NOT TESTED
  The game's MULTIPLAYER menu (it needs a network, which the cabinet does not have).

Licences: LICENSE.txt and licenses/. Built with Linaro GCC 6.3.1 for SDL 2.0.7.
