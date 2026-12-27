# Two programs to look at

Both show what SpriNT adds to an ST, in pictures. They are made with SpIDE: open the `.PRJ` file there, or see "Without SpIDE" in the [manual](../docs/MANUAL.md). `build-all.sh` of package-scripts makes a version for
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
