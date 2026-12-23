# Changelog

Changes for players and developers, newest first. "Tested on the console" means that a person played with the change on a
Switch. The other changes are only tested on Linux.

## Not released

- The minimap no longer breaks for single frames. The game got the signal that a draw was done before the copy thread had
  read the vertices of that draw, so icons showed the vertices of other icons. Tested on the console in a race.
- Fewer stutters while you drive: the program saves its pipeline cache on a loading screen, or after ten minutes. Each save
  writes about 20 MB to the SD card, and frames took 65 to 290 ms in that time. Tested on the console: three saves in 18
  minutes, all at loading pauses.
