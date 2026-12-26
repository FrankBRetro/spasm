; SpIDE form
form main "Primes" window 336 160 remember open=main_open
label l1 16 16 128 16 "Prime numbers up to"
edit limit 180 16 72 16 "200000" max=7
progress bar 16 48 304 16 "0 100"
label found 16 76 304 16 "Press Start"
label l2 16 100 64 16 "Notes:"
edit notes 80 100 232 16 "" max=26
button go 16 124 96 24 "Start" default click=start
button halt 224 124 96 24 "Stop" disabled click=halt
