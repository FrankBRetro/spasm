# Three programs to look at

The first two show what SpriNT adds to an ST, in pictures; the third measures it. Those two are made with SpIDE: open the `.PRJ` file there, or see "Without SpIDE" in the [manual](../docs/MANUAL.md). `build-all.sh` of package-scripts makes a version for
every ST and one for the 68030, and puts them into `APPS\DEMOS`. So far they have only run on the simulated Atari of this project, not yet on SpriNT itself.

## Sort Race: threads

![Sort Race](../docs/images/sortrace.png)

Six ways to put the same bars in order, each in a thread of its own. *Run* chooses whether all go at the same time or one after another, and the line at the bottom says how long it
took. Meanwhile the window can be moved, the speed changed or the race stopped. *Flat out* lets them run as fast as they can.

Under TOS and MultiTOS, which have no threads, it works too, but the six always go one after another.

## On Time: real time

![On Time](../docs/images/ontime.png)

Anna and Ben juggle. Each is a thread that has to be there at the right moment, three times a second, to catch a ball. *How busy is the Atari?* starts up to eight other threads that compute
all the time. Whoever has the priority *Real time* goes first and catches the balls; whoever has to take turns with the others comes too late and drops them. Give both the same
priority, or change them over, and see what happens. With *Let me hear it* one hears each catch, and each ball that falls.

*Details* shows how many milliseconds too late each of them woke up, and how late a hand may be. This one needs SpriNT.

## Response: how long one waits

`make -C apps/response` makes `RESPONSE.PRG`, for every ST with MultiTOS or SpriNT and for SpriNTtoMac. Put it into `C:\`, start it, and press a key again and again, not too fast, until it is
finished: 60 keys for each kind of load. It notes when a key's byte comes from the keyboard (in the interrupt), when the event is there, and when the letter is on the screen, while

- nothing else runs, or one or two programs that compute,
- a program sends AES messages without a pause, and has the windows drawn again,
- a program works with folders, files, pipes and memory and starts other programs,
- all of these run at once,
- the program itself computes: in slices between the events, and in a thread (SpriNT only).

The median, 95 % and the worst are in `C:\RESPONSE.TXT`, every single time in `C:\RESPONSE.CSV`.

MultiTOS and SpriNT with the same AES (Atari's `GEM.SYS`) on an emulated STE, 8 MHz, TOS 2.06, high resolution, 27 December 2026. Milliseconds from the key to the letter on the screen,
median and 95 %:

| Load | MultiTOS | SpriNT |
|---|---|---|
| Nothing else | 106, 124 | 123, 187 |
| 1 busy program | 182, 277 | 174, 242 |
| 2 busy programs | 330, 509 | 226, 299 |
| AES messages, redraws | 166, 309 | 254, 424 |
| Files, pipes, programs | 220, 358 | 179, 246 |
| All of these at once | 546, 893 | 359, 788 |
| Own work, in slices | 171, 245 | 215, 270 |
| Own work, in a thread | | 173, 225 |

SpriNTtoMac, with its own AES, takes 2 to 5 ms in all of them but the slices (52, 86), with 4 processors. The loads run as fast as the system lets them, so a faster system also gets more load.
